#define _POSIX_C_SOURCE 200809L

#include "shell.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void restore_default_sigint(void) {
    struct sigaction dfl;
    memset(&dfl, 0, sizeof(dfl));
    dfl.sa_handler = SIG_DFL;//setam la default
    sigemptyset(&dfl.sa_mask);
    sigaction(SIGINT, &dfl, NULL);//aplica
}

static void ignore_sigint(struct sigaction *old_act) {
    struct sigaction ign;
    memset(&ign, 0, sizeof(ign));
    ign.sa_handler = SIG_IGN;//inversam, handle-uim sigint
    sigemptyset(&ign.sa_mask);
    sigaction(SIGINT, &ign, old_act);//punem la loc ce handler era deja aplicat
}

static int wait_for_child(pid_t pid) {
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR) {//sa nu fie intrerupt de alte semnale
            continue;
        }
        perror("waitpid");
        return -1;
    }

    if (WIFEXITED(status)) {//daca s a terminat normal
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        if (WTERMSIG(status) == SIGINT) {
            printf("\n");//handle pentru cand dam ctrl c
        }
        return 128 + WTERMSIG(status);
    }
    return -1;
}

int run_process(char **argv) {
    struct sigaction old_int;
    ignore_sigint(&old_int);

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        sigaction(SIGINT, &old_int, NULL);
        return -1;
    }

    if (pid == 0) {
        restore_default_sigint();
        execvp(argv[0], argv);
        perror(argv[0]);
        exit(EXIT_FAILURE);
    }

    int rc = wait_for_child(pid);
    sigaction(SIGINT, &old_int, NULL);
    return rc;
}

int run_process_ensure_nl(char **argv) {
    int pfd[2];
    if (pipe(pfd) < 0) {
        perror("pipe");
        return -1;
    }

    struct sigaction old_int;
    ignore_sigint(&old_int);

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        close(pfd[0]);
        close(pfd[1]);
        sigaction(SIGINT, &old_int, NULL);
        return -1;
    }

    if (pid == 0) {
        restore_default_sigint();
        close(pfd[0]);
        dup2(pfd[1], STDOUT_FILENO);
        close(pfd[1]);
        execvp(argv[0], argv);
        perror(argv[0]);
        exit(EXIT_FAILURE);
    }

    close(pfd[1]);

    char buf[512];
    ssize_t n;
    char last_char = '\n';
    int saw_output = 0;

    while ((n = read(pfd[0], buf, sizeof(buf))) > 0) {
        saw_output = 1;
        last_char = buf[n - 1];
        ssize_t written = 0;
        while (written < n) {
            ssize_t w = write(STDOUT_FILENO, buf + written, (size_t)(n - written));
            if (w < 0) {
                if (errno == EINTR) {
                    continue;
                }
                break;
            }
            written += w;
        }
    }
    close(pfd[0]);

    if (saw_output && last_char != '\n') {
        ssize_t r = write(STDOUT_FILENO, "\n", 1);
        (void)r;
    }

    int rc = wait_for_child(pid);
    sigaction(SIGINT, &old_int, NULL);
    return rc;
}

int run_process_capture(char **argv, char *out_buf, size_t out_size) {
    int pfd[2];
    if (pipe(pfd) < 0) {
        perror("pipe");
        return -1;
    }

    struct sigaction old_int;
    ignore_sigint(&old_int);

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        close(pfd[0]);
        close(pfd[1]);
        sigaction(SIGINT, &old_int, NULL);
        return -1;
    }

    if (pid == 0) {
        restore_default_sigint();
        close(pfd[0]);
        dup2(pfd[1], STDOUT_FILENO);
        close(pfd[1]);

        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) {
            dup2(devnull, STDERR_FILENO);//redirectionam mesajele de eroare in dev null, gestionam in main
            close(devnull);
        }

        execvp(argv[0], argv);
        exit(EXIT_FAILURE);
    }

    close(pfd[1]);

    size_t total = 0;
    char tmp[256];
    ssize_t n;
    while ((n = read(pfd[0], tmp, sizeof(tmp))) > 0) {
        if (out_buf != NULL && out_size > 1 && total < out_size - 1) {
            size_t avail = (out_size - 1) - total;
            size_t to_copy = ((size_t)n < avail) ? (size_t)n : avail;
            memcpy(out_buf + total, tmp, to_copy);
            total += to_copy;
        }
    }//citim pana terminam pipe ul ca sa nu ramana copil zombie
    if (out_buf != NULL && out_size > 0) {
        out_buf[total] = '\0';
    }
    close(pfd[0]);

    int rc = wait_for_child(pid);
    sigaction(SIGINT, &old_int, NULL);
    return rc;
}
