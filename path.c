#include "shell.h"
#include <stdio.h>
#include <string.h>

void resolve_remote_path(const char *cwd, const char *input, char *out, size_t out_size) {
    char combined[MAX_PATH * 2];

    if (input == NULL || input[0] == '\0') {
        snprintf(combined, sizeof(combined), "%s", cwd);
    } else if (input[0] == '/') {
        snprintf(combined, sizeof(combined), "%s", input);
    } else if (strcmp(cwd, "/") == 0) {
        snprintf(combined, sizeof(combined), "/%s", input);
    } else {
        snprintf(combined, sizeof(combined), "%s/%s", cwd, input);
    }

    char *parts[MAX_PATH / 2];
    int depth = 0;
    char *p = combined;

    while (*p != '\0') {
        while (*p == '/') {
            p++;
        }
        if (*p == '\0') {
            break;
        }

        char *start = p;
        while (*p != '\0' && *p != '/') {
            p++;
        }
        if (*p == '/') {
            *p++ = '\0';
        }

        if (strcmp(start, ".") == 0) {
            continue;
        } else if (strcmp(start, "..") == 0) {
            if (depth > 0) {
                depth--;
            }
        } else if (depth < (int)(MAX_PATH / 2)) {
            parts[depth++] = start;
        }
    }

    if (depth == 0) {
        snprintf(out, out_size, "/");
        return;
    }

    size_t pos = 0;
    out[0] = '\0';
    for (int i = 0; i < depth; i++) {
        int written = snprintf(out + pos, out_size - pos, "/%s", parts[i]);
        if (written < 0 || (size_t)written >= out_size - pos) {
            break;
        }
        pos += (size_t)written;
    }
}

const char *get_basename(const char *path) {
    const char *slash = strrchr(path, '/');
    return (slash != NULL) ? slash + 1 : path;
}
