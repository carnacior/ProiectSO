#define _POSIX_C_SOURCE 200809L

#include "shell.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static volatile sig_atomic_t got_sigint = 0;

static void sigint_handler(int sig) {
    (void)sig;
    got_sigint = 1;
    ssize_t r = write(STDOUT_FILENO, "\n", 1);
    (void)r;
}

static void setup_signals(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigint_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    if (sigaction(SIGINT, &sa, NULL) < 0) {
        perror("sigaction");
        exit(EXIT_FAILURE);
    }
}

static void print_help(void) {
    printf("Comenzi Dropbox (remote):\n");
    printf("  cd [dir]                 - schimba directorul curent in Dropbox\n");
    printf("  pwd                      - afiseaza directorul curent din Dropbox\n");
    printf("  ls, mkdir, rm, cp, mv    - operatii pe fisiere/directoare Dropbox\n");
    printf("  du, search, account      - informatii si cautare in Dropbox\n");
    printf("Transfer local <-> Dropbox:\n");
    printf("  put <local> [remote]     - incarca un fisier local in Dropbox\n");
    printf("  get <remote> [local]     - descarca un fisier din Dropbox local\n");
    printf("Comenzi locale & shell:\n");
    printf("  lcd [dir]                - schimba directorul curent local\n");
    printf("  lpwd                     - afiseaza directorul curent local\n");
    printf("  lls [args]               - listeaza fisierele locale\n");
    printf("  !<cmd> [args]            - executa o comanda locala (ex: !touch a.txt)\n");
    printf("  help / exit              - ajutor / inchidere shell\n");
}

static int is_flag(const char *arg) {
    return arg[0] == '-';
}

static void handle_dbx_command(int argc, char **args, const char *remote_cwd) {
    char *dbx_argv[MAX_ARGS + 3];
    char resolved[MAX_ARGS][MAX_PATH];
    int out_idx = 0;
    int res_idx = 0;
    const char *cmd = args[0];

    dbx_argv[out_idx++] = "dbxcli";
    dbx_argv[out_idx++] = args[0];

    if (strcmp(cmd, "ls") == 0 || strcmp(cmd, "du") == 0) {
        int has_path = 0;
        for (int i = 1; i < argc; i++) {
            if (is_flag(args[i])) {
                dbx_argv[out_idx++] = args[i];
            } else {
                has_path = 1;
                resolve_remote_path(remote_cwd, args[i], resolved[res_idx], MAX_PATH);
                dbx_argv[out_idx++] = resolved[res_idx++];
            }
        }
        if (!has_path && strcmp(remote_cwd, "/") != 0) {
            snprintf(resolved[res_idx], MAX_PATH, "%s", remote_cwd);
            dbx_argv[out_idx++] = resolved[res_idx++];
        }
	} else if (strcmp(cmd, "mkdir") == 0 || strcmp(cmd, "rm") == 0 ||
               strcmp(cmd, "cp") == 0 || strcmp(cmd, "mv") == 0) {
          for (int i = 1; i < argc; i++) {
            if (is_flag(args[i])) {
                dbx_argv[out_idx++] = args[i];
            } else {
                resolve_remote_path(remote_cwd, args[i], resolved[res_idx], MAX_PATH);
                if ((strcmp(cmd, "cp") == 0 || strcmp(cmd, "mv") == 0) &&
                    resolved[res_idx][0] == '/' && resolved[res_idx][1] != '\0') {
                    dbx_argv[out_idx++] = resolved[res_idx] + 1;
                } else {
                    dbx_argv[out_idx++] = resolved[res_idx];
                }
                res_idx++;
            }
        }
	}
	else if (strcmp(cmd, "put") == 0) {
        const char *local_file = NULL;
        int non_flag_count = 0;

        for (int i = 1; i < argc; i++) {
            if (is_flag(args[i])) {
                dbx_argv[out_idx++] = args[i];
            } else {
                non_flag_count++;
                if (non_flag_count == 1) {//prima cale e locala, nu trebuie rezolvata
                    local_file = args[i];
                    dbx_argv[out_idx++] = args[i];
                } else {//calea remote, trecem tot ca sa nu ramana zombie
                    resolve_remote_path(remote_cwd, args[i], resolved[res_idx], MAX_PATH);
                    dbx_argv[out_idx++] = resolved[res_idx++];
                }
            }
        }

        if (local_file == NULL) {
            fprintf(stderr, "Folosire: put <fisier_local> [cale_remote]\n");
            return;
        }

        struct stat st;
        if (stat(local_file, &st) != 0) {//verificam ca e valid fisierul local
            perror(local_file);
            return;
        }
        if (S_ISDIR(st.st_mode)) {
            fprintf(stderr, "put: '%s' este un director (dbxcli put accepta doar fisiere)\n", local_file);
            return;
        }

        if (non_flag_count == 1) {
            resolve_remote_path(remote_cwd, get_basename(local_file), resolved[res_idx], MAX_PATH);//lipim fisierul dat la cwd
            dbx_argv[out_idx++] = resolved[res_idx++];
        }
    } else if (strcmp(cmd, "get") == 0) {
        int non_flag_count = 0;

        for (int i = 1; i < argc; i++) {
            if (is_flag(args[i])) {
                dbx_argv[out_idx++] = args[i];
            } else {
                non_flag_count++;
                if (non_flag_count == 1) {
                    resolve_remote_path(remote_cwd, args[i], resolved[res_idx], MAX_PATH);
                    dbx_argv[out_idx++] = resolved[res_idx++];
                } else {
                    dbx_argv[out_idx++] = args[i];
                }
            }
        }

        if (non_flag_count == 0) {
            fprintf(stderr, "Folosire: get <fisier_remote> [cale_locala]\n");
            return;
        }
    } else {
        for (int i = 1; i < argc; i++) {
            dbx_argv[out_idx++] = args[i];
        }
    }

    dbx_argv[out_idx] = NULL;//inchidem vectorul

    if (strcmp(cmd, "ls") == 0) {
        run_process_ensure_nl(dbx_argv);//daca e ls sa puna si newline
    } else {
        run_process(dbx_argv);
    }
}

int main(void) {
    char line[MAX_LINE];
    char *args[MAX_ARGS];
    char remote_cwd[MAX_PATH] = "/";
    char local_cwd[MAX_PATH];

    setup_signals();
    printf("Dropbox Shell (scrie 'help' sau 'exit')\n");

    while (1) {
        printf("dbx [%s]> ", remote_cwd);
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            if (got_sigint) {
                got_sigint = 0;
                clearerr(stdin);
                continue;
            }
            printf("\n");
            break;
        }

        int argc = parse_line(line, args, MAX_ARGS);
        if (argc == 0) {
            continue;
        }

        if (strcmp(args[0], "exit") == 0 || strcmp(args[0], "quit") == 0) {
            break;
        }

        if (strcmp(args[0], "help") == 0) {
            print_help();
            continue;
        }

        /* Navigare remote (Dropbox) */
        if (strcmp(args[0], "pwd") == 0) {
            printf("%s\n", remote_cwd);
            continue;
        }//doar afisam cwd

        if (strcmp(args[0], "cd") == 0) {
            if (argc < 2) {
                snprintf(remote_cwd, sizeof(remote_cwd), "/");
                continue;
            }//daca e doar cd reseteaza la radacina
            char target[MAX_PATH];
            resolve_remote_path(remote_cwd, args[1], target, sizeof(target));

            if (strcmp(target, "/") == 0) {
                snprintf(remote_cwd, sizeof(remote_cwd), "/");
            } else {
                char out[MAX_PATH * 2];
                char *check_argv[] = {"dbxcli", "ls", target, NULL};
                int rc = run_process_capture(check_argv, out, sizeof(out));

                if (rc != 0) {//facem ls si verificam existenta destinatiei
                    fprintf(stderr, "cd: '%s' nu exista in Dropbox\n", target);
                } else {
                    size_t len = strlen(out);
                    while (len > 0 && (out[len - 1] == '\n' || out[len - 1] == '\r' ||
                                       out[len - 1] == ' '  || out[len - 1] == '\t')) {
                        out[--len] = '\0';
                    }//pregatim out de comparare inlocuind spatiile libere cu /0 cum avem si in target
                    if (strcmp(out, target) == 0) {
                        fprintf(stderr, "cd: '%s' este un fisier, nu un director\n", target);
                    } else {
                        snprintf(remote_cwd, sizeof(remote_cwd), "%s", target);
                    }
                }
            }
            continue;
        }

        /* Comenzi locale */
        if (strcmp(args[0], "lpwd") == 0) {
            if (getcwd(local_cwd, sizeof(local_cwd)) != NULL) {
                printf("%s\n", local_cwd);
            } else {
                perror("getcwd");
            }
            continue;
        }

        if (strcmp(args[0], "lcd") == 0) {
            const char *dest = (argc >= 2) ? args[1] : getenv("HOME");
            if (dest == NULL) {
                fprintf(stderr, "lcd: HOME nu este setat\n");
            } else if (chdir(dest) != 0) {
                perror("lcd");
            }
            continue;
        }

        if (strcmp(args[0], "lls") == 0) {
            char *ls_argv[MAX_ARGS + 1];
            ls_argv[0] = "ls";
            for (int i = 1; i < argc; i++) {
                ls_argv[i] = args[i];
            }
            ls_argv[argc] = NULL;
            run_process(ls_argv);
            continue;
        }

        if (args[0][0] == '!') {
            char *local_argv[MAX_ARGS + 1];
            int idx = 0;

            if (args[0][1] != '\0') {
                local_argv[idx++] = args[0] + 1;//da comanda fara !
                for (int i = 1; i < argc; i++) {
                    local_argv[idx++] = args[i];
                }
            } else if (argc > 1) {//comanda nu e lipita de !
                for (int i = 1; i < argc; i++) {
                    local_argv[idx++] = args[i];
                }
            } else {//doar !, nu facem nimic
                continue;
            }
            local_argv[idx] = NULL;
            run_process(local_argv);
            continue;
        }

        /* Comenzi dbxcli */
        handle_dbx_command(argc, args, remote_cwd);
    }

    return 0;
}
