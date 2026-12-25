# Dropbox Shell (`dbxshell`)

Shell interactiv *userland* scris in C pentru gestionarea fisierelor din Dropbox prin intermediul `dbxcli`.

## Functionalitati

* **Navigare stateful in Dropbox:** mentine directorul curent virtual (`remote_cwd`) cu suport pentru cai relative, absolute, `.`, `..` si nume cu spatii (intre ghilimele).
* **Validare la `cd`:** verifica prin `dbxcli` daca tinta exista si blocheaza intrarea in fisiere.
* **Comenzi locale integrate:** `lpwd`, `lcd`, `lls` si executia oricarei comenzi Linux cu prefixul `!` (ex: `!touch demo.txt`).
* **Transfer si operatii Dropbox:** `ls`, `mkdir`, `rm`, `cp`, `mv`, `put`, `get`, `du`, `search`, `account` (plus orice alta comanda suportata de `dbxcli`).
* **Gestionarea proceselor si a semnalelor:** creare de procese copil cu `fork()`, `execvp()` si `waitpid()` (fara procese *zombie*), pipe-uri pentru capturarea output-ului si tratarea `SIGINT` (`Ctrl+C`) prin `sigaction()` — opreste doar comanda copil, nu shell-ul.

## Structura proiectului

| Fisier | Rol |
| :--- | :--- |
| `main.c` | Bucla principala, promptul `dbx [/...]>`, comenzi built-in, tratare `SIGINT` si dispatch catre `dbxcli` |
| `parser.c` | Parsarea comenzilor si argumentelor, cu suport pentru ghilimele |
| `path.c` | Rezolvarea si normalizarea cailor remote (`resolve_remote_path`, `get_basename`) |
| `exec.c` | Lansarea si monitorizarea proceselor copil (`run_process`, `run_process_capture`, `run_process_ensure_nl`) |
| `shell.h` | Constante si prototipurile functiilor publice |
| `Makefile` | Automatizarea compilarii (`make` / `make clean`) |

## Cerinte preliminare

* Sistem de operare Linux, `gcc` si `make`
* [`dbxcli`](https://github.com/dropbox/dbxcli) instalat in `PATH` si autentificat pe un cont Dropbox

## Compilare si rulare

```bash
make
./dbxshell
