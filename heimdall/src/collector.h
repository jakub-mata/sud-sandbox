#ifndef _COLLECTOR_H
#define _COLLECTOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#define NSYSCALLS 512

typedef struct collector {
    size_t counters[NSYSCALLS];
    size_t nactive;
} collector_t;

int collector_init(collector_t* self);
int collect(collector_t* self, long syscall_nr);
bool is_empty(collector_t* self);
void reset(collector_t* self);
void report(collector_t* self, FILE* f);

#endif
