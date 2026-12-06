#include "collector.h"
#include <stdio.h>
#include <string.h>

int collector_init(collector_t* self) {
    if (self == NULL) {
        return -1;
    }
    reset(self);
    return 0;
}

int collect(collector_t* self, long syscall_nr) {
    if (self == NULL || syscall_nr < 0 || syscall_nr >= NSYSCALLS) {
        return -1;
    }
    if (self->counters[syscall_nr] == 0) {
        self->nactive++;
    }
    self->counters[syscall_nr] += 1;
    return 0;
}

bool is_empty(collector_t* self) {
    for (size_t i = 0; i < NSYSCALLS; i++) {
        if (self->counters[i] != 0) {
            return false;
        }
    }
    return true;
}

void reset(collector_t* self) {
    memset(self->counters, 0, sizeof(self->counters));
    self->nactive = 0;
}

void report(collector_t* self, FILE* f) {
    for (size_t i = 0; i < NSYSCALLS; i++) {
        if (self->counters[i] != 0) {
            fprintf(f, "%zu,", i);
        }
    }
}
