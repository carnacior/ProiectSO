#ifndef SHELL_H
#define SHELL_H

#include <stddef.h>

#define MAX_LINE 1024
#define MAX_ARGS 64
#define MAX_PATH 1024

int parse_line(char *line, char **argv, int max_args);

int run_process(char **argv);
int run_process_ensure_nl(char **argv);
int run_process_capture(char **argv, char *out_buf, size_t out_size);

void resolve_remote_path(const char *cwd, const char *input, char *out, size_t out_size);
const char *get_basename(const char *path);

#endif
