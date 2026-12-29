#pragma once

#include "../colors.h"

enum WHO_ABBR {
    WHO__MUSEUM,
    WHO__DIRECTOR,
    WHO__VISITOR,
    WHO__SECURITY,
    WHO__CHILD,
    WHO__CASHIER,
    WHO__COUNT
};

static const char* const WHO_NAME[WHO__COUNT] = {
    "MUSEUM",
    "DIRECTOR",
    "VISITOR",
    "SECURITY",
    "CHILD",
    "CASHIER"
};

static void (* const WHO_CLR[WHO__COUNT])(void) = {
    cyan,
    magenta,
    blue,
    red,
    yellow,
    green
};
