#pragma once

#include "../colors.h"

enum ACTION_ABBR {
    ACTION__ENTERED,
    ACTION__LEFT,
    ACTION__OPENED,
    ACTION__CLOSED,
    ACTION__PAID,
    ACTION__RECEIVED_PAY,
    ACTION__RECEIVED_TICKET,
    ACTION__RESERVED_FREE,
    ACTION__REFUNDED,
    ACTION__REJECTED,
    ACTION__PAUSED,
    ACTION__RESUMED,
    ACTION__EVACUATING,
    ACTION__REPORTED,
    ACTION__COUNT
};

static const char* const ACTION_NAME[ACTION__COUNT] = {
    "ENTERED",
    "LEFT",
    "OPENED",
    "CLOSED",
    "PAID",
    "RECEIVED_PAY",
    "RECEIVED_TICKET",
    "RESERVED_FREE",
    "REFUNDED",
    "REJECTED",
    "PAUSED",
    "RESUMED",
    "EVACUATING",
    "REPORTED"
};

static void (* const ACTION_CLR[ACTION__COUNT])(void) = {
    green,
    red,
    green,
    red,
    yellow,
    yellow,
    green,
    cyan,
    magenta,
    red,
    magenta,
    green,
    red,
    cyan
};
