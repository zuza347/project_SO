#pragma once

#include <stdio.h>

enum LOG_WHO {
    WHO__VISITOR = 1,
    WHO__VISITORS,
    WHO__CASHIER,
    WHO__SECURITY,
    WHO__DIRECTOR
};

enum LOG_ACTION {
    ACTION__ENTERED = 1,
    ACTION__RECIVED_BILL,
    ACTION__LEFT,
    ACTION__OPENED,
    ACTION__RECIVED_PAY,
    ACTION__CLOSED
};

enum LOG_LOCATION {
    LOCATION__MUSEUM = 1,
    LOCATION__CASH_QUEUE,
    LOCATION__SECURITY_QUEUE,
    LOCATION__MUSEUM_COMPLEX
};

enum LOG_REASON {
    REASON__NONE = 1,
    REASON__NOT_ENOUGH_SPACE,
    REASON__SPACE_AVAILABLE,
    REASON__COMPLEX_CLOSED
};

static inline void __log_console_impl(int who, int action, int location, int reason) {
    printf("[LOG] who=%d action=%d location=%d reason=%d\n", who, action, location, reason);
    fflush(stdout);
}

#define log_console(who, action, location, reason) \
    { __log_console_impl((who), (action), (location), (reason)); }
