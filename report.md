# Lab 1 Report: Mini-shell v1
## Amha Mersha

## Overview

This report describes the design of `myshell`, a minimal Unix shell implemented
in C using `fork()`, `exec()`, and `wait()`. It covers the architecture of each
component, the design decisions made, and the key concepts learned.

---

## Design

### 1. Main Loop

The shell runs a `while(1)` loop that:
1. Calls `bg_reap()` to non-blockingly collect any finished background jobs
2. Prints the `myshell$` prompt
3. Reads a line with `fgets()`
4. Strips the trailing newline and skips blank input
5. Adds the line to history
6. Tokenizes the line into `argv[]`
7. Checks for built-ins; if not a built-in, calls `run_external()`

This matches the pseudo-code from the lecture slides almost exactly and
demonstrates why the shell is just a regular user-space program using the
Process API.

### 2. Tokenizer

The tokenizer (`tokenize()`) walks the input string character by character,
splitting on whitespace and handling quoted strings (so `echo "hello world"`
produces two tokens: `echo` and `hello world`). It also detects a trailing
`&` token and sets the `background` flag, removing it from `argv` before
passing to `execvp`.

All tokenization is done **in-place** on the input buffer by replacing
delimiters with `\0` — no heap allocation needed.

### 3. Built-ins: `cd`, `exit`, `history`

Built-ins must run **inside the shell process itself**, not in a fork'd child.
This is because:

- `cd` calls `chdir()`, which changes the working directory of the current
  process. If run in a child, the child's directory changes but the parent
  shell's directory stays the same — the effect is lost when the child exits.
- `exit` must terminate the shell itself, not a child.
- `history` reads and prints the shell's own in-memory history buffer.

`run_builtin()` checks `argv[0]` against known built-in names and handles them
before ever calling `fork()`.

### 4. External Commands: `fork()` + `execvp()` + `wait()`

For any non-built-in command, `run_external()` follows the classic pattern:

```
pid = fork();
if (pid == 0)  → child: setup_redirection(), then execvp()
else           → parent: waitpid() (or bg_add() if background)
```

`execvp()` is used (not `execve`) because it handles `PATH` lookup
automatically — the user can type `ls` instead of `/bin/ls`.

If `execvp()` returns, it failed. The child prints an error using `strerror`
and calls `_exit(127)`. The `127` exit code is the Unix convention for
"command not found" and is what the parent sees via `WEXITSTATUS`.

### 5. Redirection (`>` and `<`)

`setup_redirection()` runs **in the child**, after `fork()` but before
`execvp()`. It scans `argv` for `>` or `<` tokens, opens the target file,
and calls `dup2()` to replace `STDOUT_FILENO` (1) or `STDIN_FILENO` (0) with
the file descriptor. The redirection tokens are then removed from `argv`.

Because `dup2` happens before `execvp`, the new program inherits the
redirected file descriptors and writes/reads from the file without knowing
anything special was done — the shell set it up transparently.

### 6. Background Execution (`&`) and `WNOHANG` Reaping

If the last token in a command is `&`, the parent skips `waitpid()` and
instead stores the child PID in a background job list (`bg_pids[]`).

Before every prompt, `bg_reap()` iterates the list and calls:
```c
waitpid(bg_pids[i], &status, WNOHANG);
```
`WNOHANG` means "return immediately if no child has exited yet" — it is
non-blocking. This prevents background children from becoming zombies while
also not blocking the shell from accepting new commands.

### 7. History

A fixed-size circular buffer of `char *` pointers (max 10 entries) stores
`strdup`'d copies of each command line. When full, the oldest entry is freed
and the array is shifted. The `history` built-in prints the buffer.

---

## What I Learned

**`fork()` return values are the core of everything.** The same `fork()` call
produces two different execution contexts differentiated only by return value
(0 in child, child PID in parent). Getting this wrong — for example, calling
`exec()` in the parent instead of the child — would replace the shell itself.

**`exec()` does not return on success.** Any code written after `execvp()` is
only reachable if `execvp` fails. This makes error handling mandatory — if you
don't check, you silently get undefined behavior.

**`cd` cannot be external.** Before writing this shell I knew `cd` was a
built-in but never fully understood why. Implementing it made it concrete:
`chdir()` only affects the calling process. A child that changes directory
and exits leaves no trace in the parent.

**Zombies are easy to create by accident.** In early iterations without
`WNOHANG` reaping, running several background jobs accumulated zombie entries
visible with `ps -el | grep Z`. Adding the `bg_reap()` call before each
prompt cleaned this up.

**`dup2()` is elegant.** Redirection is implemented entirely in the child
before `exec()` — the executed program has no idea its stdin/stdout was
redirected. This is a clean separation of concerns between shell and program.

---

## Testing

| Test | Expected | Result |
|---|---|---|
| `ls` | lists files | ✓ |
| `pwd` | prints cwd | ✓ |
| `cd /tmp && pwd` | shows `/tmp` | ✓ |
| `fake_cmd` | error + status 127 | ✓ |
| `echo hi > out.txt` | file created | ✓ |
| `cat < out.txt` | prints file | ✓ |
| `sleep 5 &` | background, no block | ✓ |
| `history` | shows last commands | ✓ |
| `exit 42` | exits with code 42 | ✓ |

---

## Known Limitations

- No pipe (`|`) support
- No `>>` (append) redirection
- History does not persist across sessions
- No signal handling (`Ctrl+C` kills the shell, not just the foreground job)
