#pragma once

#include "../colors.h"

enum LOCATION_ABBR {
    LOCATION__MUSEUM,
    LOCATION__CASH_QUEUE,
    LOCATION__SECURITY_STATION,
    LOCATION__EXHIBITION_HALL,
    LOCATION__COUNT
};

static const char* const LOCATION_NAME[LOCATION__COUNT] = {
    "MUSEUM",
    "CASH_QUEUE",
    "SECURITY_STATION",
    "EXHIBITION_HALL"
};

static void (* const LOCATION_CLR[LOCATION__COUNT])(void) = {
    cyan,
    blue,
    yellow,
    green
};
