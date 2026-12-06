#ifndef _OBSERVER_H
#define _OBSERVER_H

#include "collector.h"
#include <sys/types.h>

typedef struct observer {
    collector_t* collector;
} observer_t;

int observer_init(observer_t* self, collector_t* collector);
int launch(observer_t* self, char** argv, int reps);

#endif
