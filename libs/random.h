#pragma once

#include <stdlib.h>
#include <unistd.h>
#include "config.h"

static inline int rand_int(int min, int max) {
    if (min >= max) return min;
    return min + rand() % (max - min + 1);
}

static inline void imitate_time(int time_sec) {
    if (SLEEP_ACTIVE && time_sec > 0) {
        sleep((unsigned int)time_sec);
    }
}
