#include <stdio.h>
#include "heimdall.h"

int main(int argc, char** argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <program> [args...]\n", argv[0]);
        return 1;
    }

    int reps = 5;
    if (heimdall_run(argv + 1, reps)) {
        return -1;
    }

    return 0;
}
