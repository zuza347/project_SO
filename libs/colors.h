#pragma once

#include <stdio.h>
#include <stdarg.h>

// Basic font colors
static inline void black(void)   { printf("\033[30m"); }
static inline void red(void)     { printf("\033[31m"); }
static inline void green(void)   { printf("\033[32m"); }
static inline void yellow(void)  { printf("\033[33m"); }
static inline void blue(void)    { printf("\033[34m"); }
static inline void magenta(void) { printf("\033[35m"); }
static inline void cyan(void)    { printf("\033[36m"); }
static inline void white(void)   { printf("\033[37m"); }

// Bright font colors
static inline void bright_black(void)   { printf("\033[90m"); }
static inline void bright_red(void)     { printf("\033[91m"); }
static inline void bright_green(void)   { printf("\033[92m"); }
static inline void bright_yellow(void)  { printf("\033[93m"); }
static inline void bright_blue(void)    { printf("\033[94m"); }
static inline void bright_magenta(void) { printf("\033[95m"); }
static inline void bright_cyan(void)    { printf("\033[96m"); }
static inline void bright_white(void)   { printf("\033[97m"); }

// Special
static inline void bold_underline_cyan(void) { printf("\033[1m\033[4m\033[36m"); }
static inline void bold_red(void)            { printf("\033[1m\033[31m"); }
static inline void bold_cyan(void)           { printf("\033[1m\033[36m"); }

// Reset to default font color
static inline void reset(void) { printf("\033[0m"); }

static inline void printf_clr(void (*clr)(void), const char *format, ...) {
    va_list args;

    clr();

    va_start(args, format);
    vprintf(format, args);
    va_end(args);

    reset();
}
