// Logger implementation

#include "logger.h"

#include <stdarg.h>
#include <stdio.h>

static int g_log_level = LOG_INFO;

static const char* const LEVEL_NAMES[] = {"DEBUG", "INFO", "WARN", "ERROR"};
static const char* const LEVEL_COLORS[] = {"\033[36m", "\033[32m", "\033[33m", "\033[31m"};

// Set minimum log level
void log_set_level(int level){
    g_log_level = level;
}

// Log a message
void logger_log(int level, const char* fmt, ...){
#ifdef LOG
    if (level < g_log_level)
        return;

    fprintf(stderr, "%s[%s]\033[0m ", LEVEL_COLORS[level], LEVEL_NAMES[level]);

    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);

    fprintf(stderr, "\n");
#else
    (void) level;
    (void) fmt;
#endif
}