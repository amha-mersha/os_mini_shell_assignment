# myshell — Mini-shell v1
## Amha Mersha

A minimal Unix shell built with `fork()`, `exec()`, and `wait()`.

## Build

```bash
make
```

Requires: GCC, Linux (uses POSIX APIs).

## Run

```bash
./myshell
```

## Features

### Core (Required)
| Feature | Description |
|---|---|
| Prompt loop | Prints `myshell$` and reads input |
| Tokenizer | Splits input into argv; handles quoted strings |
| `execvp` | Runs any external command found on PATH |
| `wait` + exit status | Reports non-zero exit codes to user |
| Built-in: `cd` | Changes directory inside the shell process |
| Built-in: `exit [n]` | Exits with optional status code |
| Invalid commands | Prints error and continues (exit status 127) |

### Bonus
| Feature | Description |
|---|---|
| Background `&` | Runs command without blocking (`./myshell` then `sleep 10 &`) |
| `WNOHANG` reaping | Background jobs are reaped non-blockingly before each prompt |
| Redirection `>` / `<` | Redirect stdout to file or stdin from file |
| Quoted strings | `echo "hello world"` treated as one token |
| `history` built-in | Shows last 10 commands |

## Usage Examples

```bash
myshell$ ls -l
myshell$ cd /tmp
myshell$ echo "hello world" > out.txt
myshell$ cat < out.txt
myshell$ sleep 5 &
myshell$ history
myshell$ exit 0
```

## File Structure

```
myshell.c   — full source (~230 lines)
Makefile    — build rules
README.md   — this file
REPORT.md   — design & reflection report
```
