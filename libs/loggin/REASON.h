#pragma once

#include "../colors.h"

enum REASON_ABBR {
    REASON__NONE,

    REASON__MUSEUM_CLOSED,
    REASON__NOT_ENOUGH_SPACE,
    REASON__SPACE_AVAILABLE,

    REASON__VIP,
    REASON__FREE_ONLINE_RES,
    REASON__NO_ONLINE_RES,
    REASON__CASH_CLOSED,
    REASON__PAYMENT_FINISHED,

    REASON__OVERSIZED_BAGGAGE,
    REASON__DANGEROUS_ITEM,
    REASON__NO_TICKET,
    REASON__GENDER_QUEUE_WAIT,

    REASON__PAUSED_BY_DIRECTOR,
    REASON__EVACUATION,
    REASON__COUNT
};

static const char* const REASON_NAME[REASON__COUNT] = {
    "",

    "MUSEUM_CLOSED",
    "NOT_ENOUGH_SPACE",
    "SPACE_AVAILABLE",

    "VIP",
    "FREE_ONLINE_RES",
    "NO_ONLINE_RES",
    "CASH_CLOSED",
    "PAYMENT_FINISHED",

    "OVERSIZED_BAGGAGE",
    "DANGEROUS_ITEM",
    "NO_TICKET",
    "GENDER_QUEUE_WAIT",

    "PAUSED_BY_DIRECTOR",
    "EVACUATION"
};

static void (* const REASON_CLR[REASON__COUNT])(void) = {
    white,

    cyan,
    red,
    green,

    magenta,
    cyan,
    red,
    red,
    yellow,

    red,
    bright_red,
    red,
    yellow,

    yellow,
    red
};
