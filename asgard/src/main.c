#define _GNU_SOURCE
#include "sandbox.h"
#include <signal.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/ucontext.h>
#include <ucontext.h>
#include <errno.h>
#include <stdlib.h>

#ifndef SYS_USER_DISPATCH
#define SYS_USER_DISPATCH 2
#endif

#define SIGSYS_EXIT_CODE 128+31
#define DEFAULT_POLICY_FILE "sandbox.policy"
#define UNUSED(n) (void)(n)

// From the assembly below
extern void* (syscall_dispatcher_start)(void);
extern void* (syscall_dispatcher_end)(void);
extern long enter_syscall(int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t);

static char block = SYSCALL_DISPATCH_FILTER_BLOCK;

__attribute__((used, noinline))
void ___asm_impl(void) {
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
		"ret \n\t"
	);
}

/// Forwards the syscall on behalf of the sandbox. Temporarily
/// allows syscalls and returns the result.
///
/// Only works for x86-64.
///
/// Calling convention:
///   nr  -> rax
///   arg0..arg5 -> rdi, rsi, rdx, r10, r8, r9
///   return value -> rax
inline static long emulate_syscall(siginfo_t* info, void* context) {
    ucontext_t* uctx = (ucontext_t*) context;
    greg_t* regs = uctx->uc_mcontext.gregs;
    long nr = (long)info->si_syscall;
    long a0 = (long)regs[REG_RDI];
    long a1 = (long)regs[REG_RSI];
    long a2 = (long)regs[REG_RDX];
    long a3 = (long)regs[REG_R10];
    long a4 = (long)regs[REG_R8];
    long a5 = (long)regs[REG_R9];

    block = SYSCALL_DISPATCH_FILTER_ALLOW;
    // Safe to pass extra parameters - the kernel ignores them if not needed
    errno = 0;
    long ret = enter_syscall(nr, a0, a1, a2, a3, a4, a5);
    block = SYSCALL_DISPATCH_FILTER_BLOCK;
    regs[REG_RAX] = ret;
    return ret;
}

inline static void terminate(SYSCALL_NR offender) {
    block = SYSCALL_DISPATCH_FILTER_ALLOW;
    fprintf(stderr, "Offending syscall caught: %ld\nTerminating...\n", offender);
    fflush(stderr);
    signal(SIGSYS, SIG_DFL);
    raise(SIGSYS);
    exit(SIGSYS_EXIT_CODE);
}


static void sigsys_handler(int sig, siginfo_t* info, void* context) {
    UNUSED(sig);
    block = SYSCALL_DISPATCH_FILTER_ALLOW;
    dprintf(2, "[asgard] nr=%ld block=%d @%p\n",
            (long)info->si_syscall, block, &block);
    block = SYSCALL_DISPATCH_FILTER_BLOCK;
    SYSCALL_NR nr = (SYSCALL_NR)info->si_syscall;
    if (sandbox_filter_syscall(nr)) {
        emulate_syscall(info, context);
        asm volatile (
      		"movq $0xf, %%rax \n\t"
      		"leaveq \n\t"
      		"add $0x8, %%rsp \n\t"
      		".globl syscall_dispatcher_start \n\t"
      		"syscall_dispatcher_start: \n\t"
      		"syscall \n\t"
      		"nop \n\t"
      		".globl syscall_dispatcher_end \n\t"
      		"syscall_dispatcher_end: \n\t"
      		:
      		:
      		: "rsp", "rax", "cc"
        );
        __builtin_unreachable();
    } else {
        terminate(nr);
        _exit(SIGSYS_EXIT_CODE);
    }
}

__attribute__((constructor))
static void sandbox_arm() {
    // Load polocy file
    const char* policy_path = getenv("SANDBOX_POLICY");
    if (policy_path == NULL) {
        policy_path = DEFAULT_POLICY_FILE;
    }
    if (sandbox_init(policy_path) != 0) {
        perror("sandbox_init");
        exit(1);
    }
    // Catch SIGSYS in our handler
    struct sigaction sigact = {
        .sa_sigaction = &sigsys_handler,
        .sa_flags = SA_SIGINFO
    };
    sigaction(SIGSYS, &sigact, NULL);

    // Generate SIGSYS on all user syscalls
    prctl(
        PR_SET_SYSCALL_USER_DISPATCH,
        PR_SYS_DISPATCH_ON,
        syscall_dispatcher_start,
        (int64_t)syscall_dispatcher_end - (int64_t)syscall_dispatcher_start + 1,
        &block);
}
