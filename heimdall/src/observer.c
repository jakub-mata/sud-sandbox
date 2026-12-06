#define _GNU_SOURCE
#include "observer.h"
#include <sys/ptrace.h>
#include <sys/user.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int observer_init(observer_t* self, collector_t* collector) {
    if (self == NULL || collector == NULL) {
        return -1;
    }
    self->collector = collector;
    return 0;
}

static void exec_child(char** argv) {
    ptrace(PTRACE_TRACEME, 0, NULL, NULL);
    execv(argv[0], argv);

    // UNREACHABLE
    perror("execv");
    exit(1);
}

static void collect_syscall(observer_t* self, pid_t child) {
    struct user_regs_struct regs;
    if (ptrace(PTRACE_GETREGS, child, NULL, &regs) < 0) {
        return;
    }
    /* At syscall-entry stops rax still holds -ENOSYS; orig_rax is the syscall nr. */
    if ((long long) regs.rax == -ENOSYS) {
        collect(self->collector, (long) regs.orig_rax);
    }
}

static int trace(observer_t* self, pid_t child) {
    int status;

    /* Initial stop */
    if (waitpid(child, &status, 0) < 0) {
        return -1;
    }

    while (WIFSTOPPED(status)) {
        if (ptrace(PTRACE_SYSCALL, child, NULL, NULL) < 0) {
            return -1;
        }
        if (waitpid(child, &status, 0) < 0) {
            return -1;
        }
        if (WIFSTOPPED(status)) {
            collect_syscall(self, child);
        }
    }
    return 0;
}

int launch(observer_t* self, char** argv, int reps) {
    if (self == NULL || self->collector == NULL || argv == NULL) {
        return -1;
    }
    if (!is_empty(self->collector)) {
        reset(self->collector);
    }

    for (int i = 0; i < reps; i++) {
        pid_t child = fork();
        if (child == 0) {
            exec_child(argv);
        } else if (child < 0) {
            return -1;
        } else {
            if (trace(self, child) != 0) {
                return -1;
            }
        }
    }

    return 0;
}
