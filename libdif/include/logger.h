// Simple logging utility

#ifndef LOGGER_H
#define LOGGER_H

// Log levels
typedef enum{
    LOG_DEBUG = 0, // Debug messages
    LOG_INFO = 1,  // Informational messages
    LOG_WARN = 2,  // Warnings
    LOG_ERROR = 3  // Errors
} LogLevel;

// Set minimum log level
void log_set_level(int level);

// Log a message
void logger_log(int level, const char* fmt, ...);

#ifdef LOG
    #define log_debug(...) logger_log(LOG_DEBUG, __VA_ARGS__)
    #define log_info(...) logger_log(LOG_INFO, __VA_ARGS__)
    #define log_warn(...) logger_log(LOG_WARN, __VA_ARGS__)
    #define log_error(...) logger_log(LOG_ERROR, __VA_ARGS__)
#else
    #define log_debug(...) ((void) 0)
    #define log_info(...) ((void) 0)
    #define log_warn(...) ((void) 0)
    #define log_error(...) ((void) 0)
#endif

#endif /* LOGGER_H */