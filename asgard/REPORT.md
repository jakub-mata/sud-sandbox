# Report

After *asgard* is preloaded as a shared library, it prepared the sandboxed environment. `sandbox_arm()` is marked with `__attribute__((constructor))` as serves as this entry point. Three important setup phases follow,
1. loading the policy file,
2. assigning our custom SIGSYS handler, and
3. requesting to generate SIGSYS on all user syscalls.

**Loading the policy file**

The user who launches the sandbox is *trusted*. They provide an env variable with a name for the policy file (otherwise falling back to a sensible default). The policy file uses a csv format with syscall ids as data. The user is trusted to provide a syntactically and semantically valid policy file. The whitelisted syscalls are loaded to memory and the file is no longer used.

**Assigning a custom SIGSYS handler**

```c
    struct sigaction sigact = {
        .sa_sigaction = &sigsys_handler,
        .sa_flags = SA_SIGINFO
    };
```

A `sigaction` struct is made with
- `.sa_flags` set to `SA_SIGINFO` to request more information passed to our handler and
- `.sa_sigaction` pointing to the handler,

**Requesting to generate SIGSYS on all user syscalls**

followed by a call to `PR_SET_SYSCALL_USER_DISPATCH` to generate SIGSYS on all system calls.

## Syscall Dispatch Flow

The handler uses received *siginfo_t*, which the kernel provided, to identify the syscall and its arguments. The sandbox tries to find the first match in our in-memory ACL. On a fallthrough, we raise a *SIGSYS* with the **default** handler and exit.

```c
inline static void terminate(SYSCALL_NR offender) {
    block = SYSCALL_DISPATCH_FILTER_ALLOW;
    fprintf(stderr, "Offending syscall caught: %ld\nTerminating...\n", offender);
    fflush(stderr);
    signal(SIGSYS, SIG_DFL);
    raise(SIGSYS);
    exit(SIGSYS_EXIT_CODE);
}
```

On a hit, the handler lifts the block and emulates the syscall on behalf of the application. The translation from the `x86-64` to the syscall calling convention is done manually in assembly.

```c
asm volatile (
	".globl enter_syscall \n\t"
	"enter_syscall: \n\t"
	"movq %rdi, %rax \n\t"
	"movq %rsi, %rdi \n\t"
	"movq %rdx, %rsi \n\t"
	"movq %rcx, %rdx \n\t"
	"movq %r8, %r10 \n\t"
	"movq %r9, %r8 \n\t"
	"movq 8(%rsp),%r9 \n\t"
	"syscall \n\t"
	"ret \n\t" // <- %rax contains the result of the syscall
);
```

We must now reinstate the block and transfer the result to the sandbox application. This is a *chicken-and-egg* situation:
- if we first return the result, the block remains lifted; the sandboxed app is free to send syscalls
- if we reinstate the block first, we cannot return the result. `sigreturn` is triggered to return from the handler, which raises a nested `SIGSYS`.

We use the system user dispatch API

> For PR_SYS_DISPATCH_EXCLUSIVE_ON [<offset>, <offset>+<length>) delimit a memory region interval from which syscalls are always executed directly, regardless of the userspace selector. This [...] provides a way for the signal handler to return without triggering a nested SIGSYS on (rt_)sigreturn.

to delimit the part of memory, where syscalls may be triggered directly. This memory is a potential attack surface - we therefore make it as short as possible. After obtaining the emulated syscall's result, we run the following assembly, which manually returns from the handler; if we simply returned, we would trigger `SIGSYS`.

```c
asm volatile (
	"movq $0xf, %%rax \n\t"               // sigreturn number
	"leaveq \n\t"                         // unfolding the handler block
	"add $0x8, %%rsp \n\t"
	".globl syscall_dispatcher_start \n\t"
	"syscall_dispatcher_start: \n\t"      // start of delimited syscall mem
	"syscall \n\t"                        // trigger return from handler
	"nop \n\t"
	".globl syscall_dispatcher_end \n\t"
	"syscall_dispatcher_end: \n\t"        // end of delimited syscall mem
	:
	:
	: "rsp", "rax", "cc", "memory"
);
```

## References

The initial solution involved delimiting an entire page for direct syscalls. The current fine-grained approach was inspired by a [sud sandbox](https://github.com/balexios/simple-sud-library/blob/master/sud.cpp) from *balexios*.

## Syscall Dispatch Flow Diagram

```
┌────────────────────────────────────────────────┐
│         Sandboxed app  (asgard preloaded)      │
│                                                │
│    ... application code ...                    │
│    syscall   ← nr in %rax, args in %rdi..%r9   │
│    (inside the dispatcher region)              │
└───────────────────────┬────────────────────────┘
                        │  prctl(PR_SET_SYSCALL_USER_DISPATCH,
                        │        PR_SYS_DISPATCH_ON, region, &block)
                        ▼
┌────────────────────────────────────────────────┐
│  Kernel                                        │
│  user-dispatch trap: the syscall is NOT run,   │
│  SIGSYS is generated instead                   │
└───────────────────────┬────────────────────────┘
                        │  signal delivery (SA_SIGINFO)
                        ▼
┌────────────────────────────────────────────────┐
│  sigsys_handler(int, siginfo_t*, void*)        │
│    decision: sandbox_filter_syscall(nr)?       │
└───────────────┬───────────────────┬────────────┘
          allowed                 not allowed
              │                        │
              ▼                        ▼
┌────────────────────────┐   ┌──────────────────────────┐
│  emulate_syscall()     │   │  terminate(nr)           │ -> EXIT
└───────────┬────────────┘   └──────────────────────────┘
            │  syscall result in %rax
            ▼
┌────────────────────────────────────────────────┐
│  Sandboxed app resumes after the syscall       │
│  instruction, with the result in %rax          │
└────────────────────────────────────────────────┘
```
