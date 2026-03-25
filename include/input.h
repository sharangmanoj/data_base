#ifndef INPUT_H
#define INPUT_H

#include <stddef.h>

// Reads a full line (without trailing newline). Returns 1 on success, 0 on EOF/error.
int input_read_line(char *buf, size_t buf_sz);

// Prompts user and reads a non-empty string into out (trimmed). Returns 1 on success.
int input_read_string(const char *prompt, char *out, size_t out_sz);

// Prompts user and reads an int in [min,max]. Returns 1 on success.
int input_read_int_range(const char *prompt, int min, int max, int *out);

// Prompts user and reads a double in [min,max]. Returns 1 on success.
int input_read_double_range(const char *prompt, double min, double max, double *out);

// Yes/no prompt. Returns 1 for yes, 0 for no (keeps asking until valid).
int input_confirm(const char *prompt);

#endif
