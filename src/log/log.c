#include "log.h"

#include <stdarg.h>
#include <string.h>
#include <time.h>

static LogLevel g_level = LOG_LEVEL_INFO;
static FILE *g_sink = NULL;

static const char* level_str(LogLevel lvl) {
    switch (lvl) {
        case LOG_LEVEL_ERROR: return "ERROR";
        case LOG_LEVEL_WARN:  return "WARN";
        case LOG_LEVEL_INFO:  return "INFO";
        case LOG_LEVEL_DEBUG: return "DEBUG";
        default:              return "UNK";
    }
}

void log_init(LogLevel level, FILE *sink) {
    g_level = level;
    g_sink = (sink != NULL) ? sink : stderr;
}

void log_set_level(LogLevel level) {
    g_level = level;
}

LogLevel log_get_level(void) {
    return g_level;
}

FILE* log_get_sink(void) {
    return (g_sink != NULL) ? g_sink : stderr;
}

void log_msg(LogLevel level, const char *file, int line, const char *fmt, ...) {
    if (level > g_level) return;

    FILE *out = log_get_sink();

    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);
    char ts[32];
    (void)strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &tm_now);

    fprintf(out, "%s %-5s %s:%d: ", ts, level_str(level), file, line);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(out, fmt, ap);
    va_end(ap);
    fputc('\n', out);
    fflush(out);
}

int log_level_from_string(const char *s, LogLevel *out) {
    if (s == NULL || out == NULL) return 0;
    if (strcmp(s, "error") == 0) { *out = LOG_LEVEL_ERROR; return 1; }
    if (strcmp(s, "warn")  == 0) { *out = LOG_LEVEL_WARN;  return 1; }
    if (strcmp(s, "info")  == 0) { *out = LOG_LEVEL_INFO;  return 1; }
    if (strcmp(s, "debug") == 0) { *out = LOG_LEVEL_DEBUG; return 1; }
    return 0;
}

