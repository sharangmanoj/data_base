#include "input.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void trim_in_place(char *s) {
    if (s == NULL) return;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) {
        s[n - 1] = '\0';
        n--;
    }
    size_t start = 0;
    while (s[start] && isspace((unsigned char)s[start])) start++;
    if (start > 0) memmove(s, s + start, strlen(s + start) + 1);
}

int input_read_line(char *buf, size_t buf_sz) {
    if (buf == NULL || buf_sz == 0) return 0;
    if (fgets(buf, (int)buf_sz, stdin) == NULL) return 0;
    size_t n = strlen(buf);
    if (n > 0 && buf[n - 1] == '\n') buf[n - 1] = '\0';
    trim_in_place(buf);
    return 1;
}

int input_read_string(const char *prompt, char *out, size_t out_sz) {
    if (out == NULL || out_sz == 0) return 0;
    for (;;) {
        if (prompt) {
            fputs(prompt, stdout);
            fflush(stdout);
        }
        char buf[512];
        if (!input_read_line(buf, sizeof(buf))) return 0;
        if (buf[0] == '\0') {
            fputs("Input cannot be empty. Try again.\n", stdout);
            continue;
        }
        strncpy(out, buf, out_sz - 1);
        out[out_sz - 1] = '\0';
        return 1;
    }
}

static int parse_int(const char *s, int *out) {
    if (s == NULL || out == NULL) return 0;
    errno = 0;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (errno != 0) return 0;
    if (end == s || *end != '\0') return 0;
    if (v < (-2147483647L - 1L) || v > 2147483647L) return 0;
    *out = (int)v;
    return 1;
}

static int parse_double(const char *s, double *out) {
    if (s == NULL || out == NULL) return 0;
    errno = 0;
    char *end = NULL;
    double v = strtod(s, &end);
    if (errno != 0) return 0;
    if (end == s || *end != '\0') return 0;
    *out = v;
    return 1;
}

int input_read_int_range(const char *prompt, int min, int max, int *out) {
    if (out == NULL) return 0;
    for (;;) {
        if (prompt) {
            fputs(prompt, stdout);
            fflush(stdout);
        }
        char buf[128];
        if (!input_read_line(buf, sizeof(buf))) return 0;
        int v;
        if (!parse_int(buf, &v)) {
            fputs("Invalid integer. Try again.\n", stdout);
            continue;
        }
        if (v < min || v > max) {
            printf("Out of range. Enter a value between %d and %d.\n", min, max);
            continue;
        }
        *out = v;
        return 1;
    }
}

int input_read_double_range(const char *prompt, double min, double max, double *out) {
    if (out == NULL) return 0;
    for (;;) {
        if (prompt) {
            fputs(prompt, stdout);
            fflush(stdout);
        }
        char buf[128];
        if (!input_read_line(buf, sizeof(buf))) return 0;
        double v;
        if (!parse_double(buf, &v)) {
            fputs("Invalid number. Try again.\n", stdout);
            continue;
        }
        if (v < min || v > max) {
            printf("Out of range. Enter a value between %.2f and %.2f.\n", min, max);
            continue;
        }
        *out = v;
        return 1;
    }
}

int input_confirm(const char *prompt) {
    for (;;) {
        char buf[32];
        if (prompt) {
            fputs(prompt, stdout);
            fputs(" [y/n]: ", stdout);
            fflush(stdout);
        }
        if (!input_read_line(buf, sizeof(buf))) return 0;
        for (char *p = buf; *p; p++) *p = (char)tolower((unsigned char)*p);
        if (strcmp(buf, "y") == 0 || strcmp(buf, "yes") == 0) return 1;
        if (strcmp(buf, "n") == 0 || strcmp(buf, "no") == 0) return 0;
        fputs("Please type y or n.\n", stdout);
    }
}

