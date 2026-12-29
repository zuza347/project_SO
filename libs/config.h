#pragma once

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "low.h"
#include "colors.h"
#include "global.h"

// -------------------- Sciezki --------------------
static const char* CONFIG_FILEPATH  = "./config/config.txt";
static const char* LOGGING_FILEPATH = "./logs.txt";

// -------------------- Lokalne zmienne konfiguracyjne --------------------
// Czas symulacji
static int TIME_PER_SEC;
static int TIME_START;
static int TIME_END;
static int TIME_DISP;

// Harmonogram muzeum
static int MUSEUM_OPEN_TIME;
static int MUSEUM_CLOSE_TIME;
static int MUSEUM_NOCTURNE_CLOSE_TIME;
static int MUSEUM_FREE_EVENING_CLOSE_TIME;
static int MUSEUM_EXIT_BEFORE_CLOSE_MIN;
static int MUSEUM_DAY_OF_WEEK;
static int MUSEUM_MONTH;
static int MUSEUM_DAY;
static int MUSEUM_MAX_CAPACITY;

// Zwiedzajacy
static int VISITOR_SPAWN_PERC;
static int VISITOR_HAS_CHILD_PERC;
static int VISITOR_VIP_PERC;
static int VISITOR_EEA_PERC;
static int VISITOR_ONLINE_RES_PERC;
static int VISITOR_MALE_PERC;
static int VISITOR_OVERSIZED_BAG_PERC;
static int VISITOR_DANGEROUS_ITEM_PERC;
static int VISITOR_MIN_VISIT_TIME;
static int VISITOR_MAX_VISIT_TIME;
static int VISITOR_MIN_AGE;
static int VISITOR_MAX_AGE;

// Dziecko (< 10 r.z.)
static int CHILD_MIN_AGE;
static int CHILD_MAX_AGE;

// Bilety
static int TICKET_PRICE_EEA_CFG;
static int TICKET_PRICE_NON_EEA_CFG;

// Bagaz podreczny (domyslnie 55x35x20 cm)
static int BAG_MAX_X;
static int BAG_MAX_Y;
static int BAG_MAX_Z;

// Kontrola bezpieczenstwa
static int SECURITY_STATIONS_COUNT_CFG;
static int SECURITY_MAX_PER_STATION_CFG;
static int SECURITY_MAX_QUEUE_SKIP_CFG;

// Kasjer
static int CASHIER_MIN_PAYMENT_TIME;
static int CASHIER_MAX_PAYMENT_TIME;

// Sleep
static int SLEEP_ACTIVE;

// -------------------- Pomocnicze funkcje parsowania --------------------
static inline int time_HHMM(int hour, int min) {
    return hour * 60 + min;
}

static inline int __parse_value(const char* val) {
    const char* colon = strchr(val, ':');
    if (colon != NULL) {
        int hour = atoi(val);
        int min = atoi(colon + 1);
        return time_HHMM(hour, min);
    }
    return atoi(val);
}

static inline void __trim_right(char* s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' || isspace((unsigned char)s[len - 1]))) {
        s[--len] = '\0';
    }
}

static inline void __apply_config_entry(const char* key, const char* val) {
    int v = __parse_value(val);

    if (strcmp(key, "TIME__PER_SEC") == 0) TIME_PER_SEC = v;
    else if (strcmp(key, "TIME__START") == 0) TIME_START = v;
    else if (strcmp(key, "TIME__END") == 0) TIME_END = v;
    else if (strcmp(key, "TIME__DISP") == 0) TIME_DISP = v;

    else if (strcmp(key, "MUSEUM__OPEN_TIME") == 0) MUSEUM_OPEN_TIME = v;
    else if (strcmp(key, "MUSEUM__CLOSE_TIME") == 0) MUSEUM_CLOSE_TIME = v;
    else if (strcmp(key, "MUSEUM__NOCTURNE_CLOSE_TIME") == 0) MUSEUM_NOCTURNE_CLOSE_TIME = v;
    else if (strcmp(key, "MUSEUM__FREE_EVENING_CLOSE_TIME") == 0) MUSEUM_FREE_EVENING_CLOSE_TIME = v;
    else if (strcmp(key, "MUSEUM__EXIT_BEFORE_CLOSE_MIN") == 0) MUSEUM_EXIT_BEFORE_CLOSE_MIN = v;
    else if (strcmp(key, "MUSEUM__DAY_OF_WEEK") == 0) MUSEUM_DAY_OF_WEEK = v;
    else if (strcmp(key, "MUSEUM__MONTH") == 0) MUSEUM_MONTH = v;
    else if (strcmp(key, "MUSEUM__DAY") == 0) MUSEUM_DAY = v;
    else if (strcmp(key, "MUSEUM__MAX_CAPACITY") == 0) MUSEUM_MAX_CAPACITY = v;

    else if (strcmp(key, "VISITOR__SPAWN_PERC") == 0) VISITOR_SPAWN_PERC = v;
    else if (strcmp(key, "VISITOR__HAS_CHILD_PERC") == 0) VISITOR_HAS_CHILD_PERC = v;
    else if (strcmp(key, "VISITOR__VIP_PERC") == 0) VISITOR_VIP_PERC = v;
    else if (strcmp(key, "VISITOR__EEA_PERC") == 0) VISITOR_EEA_PERC = v;
    else if (strcmp(key, "VISITOR__ONLINE_RES_PERC") == 0) VISITOR_ONLINE_RES_PERC = v;
    else if (strcmp(key, "VISITOR__MALE_PERC") == 0) VISITOR_MALE_PERC = v;
    else if (strcmp(key, "VISITOR__OVERSIZED_BAG_PERC") == 0) VISITOR_OVERSIZED_BAG_PERC = v;
    else if (strcmp(key, "VISITOR__DANGEROUS_ITEM_PERC") == 0) VISITOR_DANGEROUS_ITEM_PERC = v;
    else if (strcmp(key, "VISITOR__MIN_VISIT_TIME") == 0) VISITOR_MIN_VISIT_TIME = v;
    else if (strcmp(key, "VISITOR__MAX_VISIT_TIME") == 0) VISITOR_MAX_VISIT_TIME = v;
    else if (strcmp(key, "VISITOR__MIN_AGE") == 0) VISITOR_MIN_AGE = v;
    else if (strcmp(key, "VISITOR__MAX_AGE") == 0) VISITOR_MAX_AGE = v;

    else if (strcmp(key, "CHILD__MIN_AGE") == 0) CHILD_MIN_AGE = v;
    else if (strcmp(key, "CHILD__MAX_AGE") == 0) CHILD_MAX_AGE = v;

    else if (strcmp(key, "TICKET__PRICE_EEA") == 0) TICKET_PRICE_EEA_CFG = v;
    else if (strcmp(key, "TICKET__PRICE_NON_EEA") == 0) TICKET_PRICE_NON_EEA_CFG = v;

    else if (strcmp(key, "BAG__MAX_X") == 0) BAG_MAX_X = v;
    else if (strcmp(key, "BAG__MAX_Y") == 0) BAG_MAX_Y = v;
    else if (strcmp(key, "BAG__MAX_Z") == 0) BAG_MAX_Z = v;

    else if (strcmp(key, "SECURITY__STATIONS_COUNT") == 0) SECURITY_STATIONS_COUNT_CFG = v;
    else if (strcmp(key, "SECURITY__MAX_PER_STATION") == 0) SECURITY_MAX_PER_STATION_CFG = v;
    else if (strcmp(key, "SECURITY__MAX_QUEUE_SKIP") == 0) SECURITY_MAX_QUEUE_SKIP_CFG = v;

    else if (strcmp(key, "CASHIER__MIN_PAYMENT_TIME") == 0) CASHIER_MIN_PAYMENT_TIME = v;
    else if (strcmp(key, "CASHIER__MAX_PAYMENT_TIME") == 0) CASHIER_MAX_PAYMENT_TIME = v;

    else if (strcmp(key, "SLEEP__ACTIVE") == 0) SLEEP_ACTIVE = v;
}

static inline void __set_default_config_vars(void) {
    TIME_PER_SEC = 1;
    TIME_START = time_HHMM(9, 0);
    TIME_END = time_HHMM(18, 0);
    TIME_DISP = 0;

    MUSEUM_OPEN_TIME = time_HHMM(9, 0);
    MUSEUM_CLOSE_TIME = time_HHMM(18, 0);
    MUSEUM_NOCTURNE_CLOSE_TIME = time_HHMM(21, 0);
    MUSEUM_FREE_EVENING_CLOSE_TIME = time_HHMM(21, 45);
    MUSEUM_EXIT_BEFORE_CLOSE_MIN = EXIT_BEFORE_CLOSE_MIN;
    MUSEUM_DAY_OF_WEEK = 1;
    MUSEUM_MONTH = 4;
    MUSEUM_DAY = 3;
    MUSEUM_MAX_CAPACITY = 50;

    VISITOR_SPAWN_PERC = 80;
    VISITOR_HAS_CHILD_PERC = 20;
    VISITOR_VIP_PERC = 10;
    VISITOR_EEA_PERC = 70;
    VISITOR_ONLINE_RES_PERC = 1;
    VISITOR_MALE_PERC = 50;
    VISITOR_OVERSIZED_BAG_PERC = 10;
    VISITOR_DANGEROUS_ITEM_PERC = 2;
    VISITOR_MIN_VISIT_TIME = 60;
    VISITOR_MAX_VISIT_TIME = 120;
    VISITOR_MIN_AGE = 10;
    VISITOR_MAX_AGE = 100;

    CHILD_MIN_AGE = 1;
    CHILD_MAX_AGE = 9;

    TICKET_PRICE_EEA_CFG = TICKET_PRICE_EEA;
    TICKET_PRICE_NON_EEA_CFG = TICKET_PRICE_NON_EEA;

    BAG_MAX_X = BAG_MAX_X_DEFAULT;
    BAG_MAX_Y = BAG_MAX_Y_DEFAULT;
    BAG_MAX_Z = BAG_MAX_Z_DEFAULT;

    SECURITY_STATIONS_COUNT_CFG = SECURITY_STATIONS_COUNT;
    SECURITY_MAX_PER_STATION_CFG = SECURITY_MAX_PER_STATION;
    SECURITY_MAX_QUEUE_SKIP_CFG = SECURITY_MAX_QUEUE_SKIP;

    CASHIER_MIN_PAYMENT_TIME = 5;
    CASHIER_MAX_PAYMENT_TIME = 10;
    SLEEP_ACTIVE = 0;
}

static inline void load_config(void) {
    size_t size = 0;
    char* config = read_file(CONFIG_FILEPATH, &size);
    if (!config) return;

    char* line = config;
    while (*line != '\0') {
        char* next = strchr(line, '\n');
        if (next != NULL) {
            *next = '\0';
        }

        __trim_right(line);
        if (line[0] != '\0' && line[0] != '#') {
            char* eq = strchr(line, '=');
            if (eq != NULL) {
                *eq = '\0';
                __trim_right(line);
                __apply_config_entry(line, eq + 1);
            }
        }

        if (next == NULL) break;
        line = next + 1;
    }

    free(config);
}

static inline void set_config_vars(void) {
    __set_default_config_vars();
    load_config();

    if (TIME_PER_SEC > 0) {
        VISITOR_MIN_VISIT_TIME /= TIME_PER_SEC;
        VISITOR_MAX_VISIT_TIME /= TIME_PER_SEC;
        CASHIER_MIN_PAYMENT_TIME /= TIME_PER_SEC;
        CASHIER_MAX_PAYMENT_TIME /= TIME_PER_SEC;
    }
}

// -------------------- Walidacja konfiguracji --------------------
static int ERROR_COUNT = 0;

static inline void __check_range(int value, int min_v, int max_v, const char* name) {
    if (value < min_v || value > max_v) {
        printf_clr(bold_cyan, "%s", name);
        printf_clr(red, " must be in range [%d, %d] (got %d)\n", min_v, max_v, value);
        ERROR_COUNT++;
    }
}

static inline void __check_percentage(int value, const char* name) {
    __check_range(value, 0, 100, name);
}

static inline void __check_positive(int value, const char* name) {
    if (!(value > 0)) {
        printf_clr(bold_cyan, "%s", name);
        printf_clr(red, " must be positive (>0)\n");
        ERROR_COUNT++;
    }
}

static inline void __check_nonnegative(int value, const char* name) {
    if (!(value >= 0)) {
        printf_clr(bold_cyan, "%s", name);
        printf_clr(red, " must be non-negative (>=0)\n");
        ERROR_COUNT++;
    }
}

static inline void __check_HHMM(int value, const char* name) {
    __check_range(value, time_HHMM(0, 0), time_HHMM(23, 59), name);
}

static inline void __check_ge(int greater, int lesser, const char* name_greater, const char* name_lesser) {
    if (!(greater >= lesser)) {
        printf_clr(bold_cyan, "%s", name_greater);
        printf_clr(red, " must be greater or equal to ");
        printf_clr(bold_cyan, "%s\n", name_lesser);
        ERROR_COUNT++;
    }
}

static inline int __days_in_month(int month) {
    if (month == 2) return 29;
    if (month == 4 || month == 6 || month == 9 || month == 11) return 30;
    return 31;
}

static inline void check_config(void) {
    ERROR_COUNT = 0;

    __check_positive(TIME_PER_SEC, "TIME__PER_SEC");
    __check_HHMM(TIME_START, "TIME__START");
    __check_HHMM(TIME_END, "TIME__END");
    __check_ge(TIME_END, TIME_START, "TIME__END", "TIME__START");

    __check_HHMM(MUSEUM_OPEN_TIME, "MUSEUM__OPEN_TIME");
    __check_HHMM(MUSEUM_CLOSE_TIME, "MUSEUM__CLOSE_TIME");
    __check_HHMM(MUSEUM_NOCTURNE_CLOSE_TIME, "MUSEUM__NOCTURNE_CLOSE_TIME");
    __check_HHMM(MUSEUM_FREE_EVENING_CLOSE_TIME, "MUSEUM__FREE_EVENING_CLOSE_TIME");
    __check_ge(MUSEUM_CLOSE_TIME, MUSEUM_OPEN_TIME, "MUSEUM__CLOSE_TIME", "MUSEUM__OPEN_TIME");
    __check_ge(MUSEUM_NOCTURNE_CLOSE_TIME, MUSEUM_CLOSE_TIME, "MUSEUM__NOCTURNE_CLOSE_TIME", "MUSEUM__CLOSE_TIME");
    __check_ge(MUSEUM_FREE_EVENING_CLOSE_TIME, MUSEUM_NOCTURNE_CLOSE_TIME, "MUSEUM__FREE_EVENING_CLOSE_TIME", "MUSEUM__NOCTURNE_CLOSE_TIME");
    __check_nonnegative(MUSEUM_EXIT_BEFORE_CLOSE_MIN, "MUSEUM__EXIT_BEFORE_CLOSE_MIN");
    __check_range(MUSEUM_DAY_OF_WEEK, 1, 7, "MUSEUM__DAY_OF_WEEK");
    __check_range(MUSEUM_MONTH, 1, 12, "MUSEUM__MONTH");
    __check_range(MUSEUM_DAY, 1, __days_in_month(MUSEUM_MONTH), "MUSEUM__DAY");
    __check_positive(MUSEUM_MAX_CAPACITY, "MUSEUM__MAX_CAPACITY");

    __check_percentage(VISITOR_SPAWN_PERC, "VISITOR__SPAWN_PERC");
    __check_percentage(VISITOR_HAS_CHILD_PERC, "VISITOR__HAS_CHILD_PERC");
    __check_percentage(VISITOR_VIP_PERC, "VISITOR__VIP_PERC");
    __check_percentage(VISITOR_EEA_PERC, "VISITOR__EEA_PERC");
    __check_percentage(VISITOR_ONLINE_RES_PERC, "VISITOR__ONLINE_RES_PERC");
    __check_percentage(VISITOR_MALE_PERC, "VISITOR__MALE_PERC");
    __check_percentage(VISITOR_OVERSIZED_BAG_PERC, "VISITOR__OVERSIZED_BAG_PERC");
    __check_percentage(VISITOR_DANGEROUS_ITEM_PERC, "VISITOR__DANGEROUS_ITEM_PERC");

    __check_nonnegative(VISITOR_MIN_VISIT_TIME, "VISITOR__MIN_VISIT_TIME");
    __check_nonnegative(VISITOR_MAX_VISIT_TIME, "VISITOR__MAX_VISIT_TIME");
    __check_ge(VISITOR_MAX_VISIT_TIME, VISITOR_MIN_VISIT_TIME, "VISITOR__MAX_VISIT_TIME", "VISITOR__MIN_VISIT_TIME");

    __check_range(VISITOR_MIN_AGE, 1, 100, "VISITOR__MIN_AGE");
    __check_range(VISITOR_MAX_AGE, 1, 100, "VISITOR__MAX_AGE");
    __check_ge(VISITOR_MAX_AGE, VISITOR_MIN_AGE, "VISITOR__MAX_AGE", "VISITOR__MIN_AGE");

    __check_range(CHILD_MIN_AGE, 1, CHILD_ACCOMPANY_MAX_AGE - 1, "CHILD__MIN_AGE");
    __check_range(CHILD_MAX_AGE, 1, CHILD_ACCOMPANY_MAX_AGE - 1, "CHILD__MAX_AGE");
    __check_ge(CHILD_MAX_AGE, CHILD_MIN_AGE, "CHILD__MAX_AGE", "CHILD__MIN_AGE");
    __check_ge(VISITOR_MIN_AGE, CHILD_MAX_AGE + 1, "VISITOR__MIN_AGE", "CHILD__MAX_AGE + 1");

    __check_nonnegative(TICKET_PRICE_EEA_CFG, "TICKET__PRICE_EEA");
    __check_nonnegative(TICKET_PRICE_NON_EEA_CFG, "TICKET__PRICE_NON_EEA");

    __check_positive(BAG_MAX_X, "BAG__MAX_X");
    __check_positive(BAG_MAX_Y, "BAG__MAX_Y");
    __check_positive(BAG_MAX_Z, "BAG__MAX_Z");

    __check_range(SECURITY_STATIONS_COUNT_CFG, 1, SECURITY_STATIONS_COUNT, "SECURITY__STATIONS_COUNT");
    __check_range(SECURITY_MAX_PER_STATION_CFG, 1, SECURITY_MAX_PER_STATION, "SECURITY__MAX_PER_STATION");
    __check_range(SECURITY_MAX_QUEUE_SKIP_CFG, 0, SECURITY_MAX_QUEUE_SKIP, "SECURITY__MAX_QUEUE_SKIP");

    __check_nonnegative(CASHIER_MIN_PAYMENT_TIME, "CASHIER__MIN_PAYMENT_TIME");
    __check_nonnegative(CASHIER_MAX_PAYMENT_TIME, "CASHIER__MAX_PAYMENT_TIME");
    __check_ge(CASHIER_MAX_PAYMENT_TIME, CASHIER_MIN_PAYMENT_TIME, "CASHIER__MAX_PAYMENT_TIME", "CASHIER__MIN_PAYMENT_TIME");

    if (ERROR_COUNT != 0) {
        printf_clr(bold_red, "ERROR_COUNT: %d\n", ERROR_COUNT);
        exit(EXIT_FAILURE);
    }
}
