#ifndef LOG_H
#define LOG_H

#include <stdio.h>

typedef enum LogLevel {
    LOG_LEVEL_ERROR = 0,
    LOG_LEVEL_WARN  = 1,
    LOG_LEVEL_INFO  = 2,
    LOG_LEVEL_DEBUG = 3
} LogLevel;

void log_init(LogLevel level, FILE *sink);
void log_set_level(LogLevel level);
LogLevel log_get_level(void);
FILE* log_get_sink(void);

void log_msg(LogLevel level, const char *file, int line, const char *fmt, ...);

#define LOG_ERROR(...) log_msg(LOG_LEVEL_ERROR, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_WARN(...)  log_msg(LOG_LEVEL_WARN,  __FILE__, __LINE__, __VA_ARGS__)
#define LOG_INFO(...)  log_msg(LOG_LEVEL_INFO,  __FILE__, __LINE__, __VA_ARGS__)
#define LOG_DEBUG(...) log_msg(LOG_LEVEL_DEBUG, __FILE__, __LINE__, __VA_ARGS__)

int log_level_from_string(const char *s, LogLevel *out);

#endif
