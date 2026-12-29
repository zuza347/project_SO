#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#include "loggin/WHO.h"
#include "loggin/ACTION.h"
#include "loggin/LOCATION.h"
#include "loggin/REASON.h"

#include "low.h"
#include "colors.h"
#include "config.h"

static inline void __log_console(int who, int action, int location, int reason) {
    printf_clr(WHO_CLR[who], "%-10d", getpid());
    printf_clr(WHO_CLR[who], "%-12s", WHO_NAME[who]);
    printf_clr(ACTION_CLR[action], "%-18s", ACTION_NAME[action]);
    printf_clr(LOCATION_CLR[location], "%-20s", LOCATION_NAME[location]);
    printf_clr(REASON_CLR[reason], "%-20s", REASON_NAME[reason]);
}

static inline void log_file(const char* filepath, int who, int action, int location, int reason, const char* data) {
    char buffer[FILE_SIZE];
    snprintf(buffer, sizeof(buffer), "%-10d%-12s%-18s%-20s%-20s%s\n",
        getpid(),
        WHO_NAME[who],
        ACTION_NAME[action],
        LOCATION_NAME[location],
        REASON_NAME[reason],
        data ? data : ""
    );

    append_file(filepath, buffer);
}

static inline void log_console(int who, int action, int location, int reason) {
    __log_console(who, action, location, reason);
    printf("\n");
    log_file(LOGGING_FILEPATH, who, action, location, reason, "");
}

static inline void log_console_with_data(int who, int action, int location, int reason, char* (*data)(void)) {
    __log_console(who, action, location, reason);
    char* return_data = (data != NULL) ? data() : NULL;
    if (return_data != NULL) {
        printf("%s", return_data);
    }
    printf("\n");

    log_file(LOGGING_FILEPATH, who, action, location, reason, return_data ? return_data : "");
    free(return_data);
}
