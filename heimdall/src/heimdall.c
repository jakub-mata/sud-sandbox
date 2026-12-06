#include "heimdall.h"
#include <stdio.h>
#include <stdlib.h>
#include "collector.h"
#include "observer.h"

int heimdall_run(char **argv, int reps) {
    FILE* f = fopen("sandbox.policy", "w");
    if (f == NULL) {
        fprintf(stderr, "failed to open a policy file");
        return -1;
    }

    collector_t collector;
    if (collector_init(&collector) != 0) {
        fprintf(stderr, "failed to init collector\n");
        return 1;
    }

    observer_t observer;
    if (observer_init(&observer, &collector) != 0) {
        fprintf(stderr, "failed to init observer\n");
        return 1;
    }

    if (launch(&observer, argv, reps) != 0) {
        fprintf(stderr, "failed to trace %s\n", argv[1]);
        return 1;
    }

    int* syscalls = (int*) malloc(collector.nactive);
    if (syscalls == NULL) {
        return 1;
    }
    report(&collector, f);
    fclose(f);
    return 0;
}
