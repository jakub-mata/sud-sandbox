#include "sandbox.h"
#include <linux/prctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct policy {
    long* allowed_syscalls;
    size_t nallowed;
} policy_t;

static policy_t policy = {
    .allowed_syscalls = NULL,
    .nallowed = 0
};

/* ---- HELPERS ---- */

static int policy_init(size_t n) {
    SYSCALL_NR* buff = (SYSCALL_NR*) malloc(n * sizeof(SYSCALL_NR));
    if (buff == NULL) {
        return -1;
    }
    policy.allowed_syscalls = buff;
    policy.nallowed = 0;
    return 0;
}

static size_t get_delim_count(FILE* policy_f, int delim) {
    size_t count = 0;
    int c;

    while ((c = fgetc(policy_f)) != EOF) {
        if (c == delim) {
            count++;
        }
    }

    rewind(policy_f);
    return count;
}

static inline void add_syscall(policy_t* policy, char* line) {
    char* end;
    long nr = strtol(line, &end, 10);
    if (end != line) {
        policy->allowed_syscalls[policy->nallowed] = nr;
        policy->nallowed += 1;
    }
}

/// Loads the policy file. Each syscall number must end with
/// a comma delimeter.
static int load_policy(FILE* policy_f, policy_t* policy) {
    int delim = ',';
    char* line = NULL;
    size_t buffer_size = 0;
    ssize_t nread = 0;

    while ((nread = getdelim(&line, &buffer_size, delim, policy_f)) != -1) {
        if (nread > 0) {
            add_syscall(policy, line);
        }
    }
    // If the last value is not terminated with a delimeter
    if (nread > 0) {
        add_syscall(policy, line);
    }
    free(line);
    return 0;
}

/* ---- HEADER CONTRACT ---- */

int sandbox_init(const char *policy_filename) {
    if (policy.allowed_syscalls != NULL) {
        fprintf(stderr, "Sandbox already in use. Call sandbox_clean.");
        return -1;
    }

    FILE* policy_file = fopen(policy_filename, "r");
    if (policy_file == NULL) {
        return -1;
    }

    int delim = ',';
    size_t delim_count = get_delim_count(policy_file, delim);
    if (policy_init(delim_count + 1) != 0) {
        fclose(policy_file);
        return -1;
    }

    load_policy(policy_file, &policy);
    fclose(policy_file);
    return 0;
}


bool sandbox_filter_syscall(SYSCALL_NR nr) {
    for (size_t t = 0; t < policy.nallowed; t++) {
        if (policy.allowed_syscalls[t] == nr) {
            return true;
        }
    }
    return false;
}

void sandbox_clean() {
    if (policy.allowed_syscalls != NULL) {
        free(policy.allowed_syscalls);
        policy.allowed_syscalls = NULL;
        policy.nallowed = 0;
    }
}
