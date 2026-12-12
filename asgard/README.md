# asgard

*asgard* is a simple sandbox environment based on system call filtering for the *x86-64* architecture. Using SUD (syscall user dispatch), *asgard* catches all system calls triggered by the sandboxed application. Based on a provided ACL, it decides whether to emulate the syscall or block it and terminate the application.

## Usage

Clone the repository and build the *asgard.so* library.

```
make
```

Run *asgard.so* as a preloaded library for the application you want to sandbox.

```
LD_PRELOAD=asgard.so ./your-application [<application argument>, ...] # Adjust to your current working directory
```

*asgard* automatically looks for a *sandbox.policy* file in your current working directory with whitelisted system calls.

## Policy File

You can tell *asgard* to look for a particular name of the policy file by setting the `ASGARD_POLICY_FILE` environment variable before running your application.

```
setenv ASGARD_POLICY_FILE <specific-policy-file-name>
```

The policy file is expected to contain one syscall number per line. System calls are identified by their id (the value placed in the `%rax` register). For example, to allow your application to (only) use the `read`(0), `write`(1), `open`(2), and `close`(3) system calls, your policy file would contain the following.

> You may or may not place a newline after the last syscall id at the end of the file.

```
0
1
2
3

```

> You can use `NAME OF OUR POLICY FILE GENERATOR` to generate policy files in the correct format.

## Example

To run `ls` on your home directory, you do
```
setenv ASGARD_POLICY_FILE "ls-required-syscalls.policy"  # Should name all syscalls necessary for the ls command
LD_PRELOAD=asgard.so /bin/ls ~/  # Should list the contents of your home directory
```
