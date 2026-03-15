/*
 * myshell.c — Mini-shell v1
 * Compile: gcc -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L -o myshell
 * myshell.c Features: prompt loop, tokenizer, execvp, wait+exit status,
 *           built-ins (cd, exit, history), redirection (>, <),
 *           background execution (&), WNOHANG reaping, invalid command handling
 */

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

/* ─── Configuration ─────────────────────────────────────────── */
#define MAX_INPUT 1024
#define MAX_ARGS 64
#define HISTORY_SIZE 10
#define PROMPT "myshell$ "

/* ─── History ───────────────────────────────────────────────── */
static char *history[HISTORY_SIZE];
static int history_count = 0;

void history_add(const char *line) {
  /* drop oldest if full */
  if (history_count == HISTORY_SIZE) {
    free(history[0]);
    memmove(history, history + 1, (HISTORY_SIZE - 1) * sizeof(char *));
    history_count--;
  }
  history[history_count++] = strdup(line);
}

void history_print(void) {
  for (int i = 0; i < history_count; i++)
    printf("  %d  %s\n", i + 1, history[i]);
}

void history_free(void) {
  for (int i = 0; i < history_count; i++)
    free(history[i]);
}

/* ─── Background-job list (for WNOHANG reaping) ─────────────── */
#define MAX_BG 64
static pid_t bg_pids[MAX_BG];
static int bg_count = 0;

void bg_add(pid_t pid) {
  if (bg_count < MAX_BG)
    bg_pids[bg_count++] = pid;
}

/* Non-blocking reap of any finished background jobs */
void bg_reap(void) {
  for (int i = 0; i < bg_count;) {
    int status;
    pid_t r = waitpid(bg_pids[i], &status, WNOHANG);
    if (r > 0) {
      /* job finished */
      if (WIFEXITED(status))
        printf("[bg] PID %d exited with status %d\n", r, WEXITSTATUS(status));
      else if (WIFSIGNALED(status))
        printf("[bg] PID %d killed by signal %d\n", r, WTERMSIG(status));
      /* remove from list */
      bg_pids[i] = bg_pids[--bg_count];
    } else {
      i++;
    }
  }
}

/* ─── Tokenizer ─────────────────────────────────────────────── */
/*
 * Splits line into argv[].
 * Handles quoted strings ("hello world" → one token).
 * Returns argc; sets background=1 if trailing & found.
 */
int tokenize(char *line, char *argv[], int *background) {
  int argc = 0;
  *background = 0;
  char *p = line;

  while (*p) {
    /* skip whitespace */
    while (*p == ' ' || *p == '\t')
      p++;
    if (*p == '\0')
      break;

    if (*p == '"') {
      /* quoted token */
      p++;
      argv[argc++] = p;
      while (*p && *p != '"')
        p++;
      if (*p == '"')
        *p++ = '\0';
    } else {
      argv[argc++] = p;
      while (*p && *p != ' ' && *p != '\t')
        p++;
      if (*p)
        *p++ = '\0';
    }

    if (argc >= MAX_ARGS - 1)
      break;
  }
  argv[argc] = NULL;

  /* check for background operator as last token */
  if (argc > 0 && strcmp(argv[argc - 1], "&") == 0) {
    *background = 1;
    argv[--argc] = NULL;
  }
  return argc;
}

/* ─── Redirection helper ────────────────────────────────────── */
/*
 * Scans argv for > or < tokens, opens the file, dups the fd,
 * and removes the redirection tokens from argv.
 * Returns 0 on success, -1 on error.
 */
int setup_redirection(char *argv[], int *argc) {
  for (int i = 0; i < *argc; i++) {
    if (strcmp(argv[i], ">") == 0) {
      if (i + 1 >= *argc) {
        fprintf(stderr, "myshell: syntax error: expected file after >\n");
        return -1;
      }
      int fd = open(argv[i + 1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
      if (fd < 0) {
        perror("myshell: open");
        return -1;
      }
      dup2(fd, STDOUT_FILENO);
      close(fd);
      /* remove "> filename" from argv */
      for (int j = i; j < *argc - 2; j++)
        argv[j] = argv[j + 2];
      *argc -= 2;
      argv[*argc] = NULL;
      i--;

    } else if (strcmp(argv[i], "<") == 0) {
      if (i + 1 >= *argc) {
        fprintf(stderr, "myshell: syntax error: expected file after <\n");
        return -1;
      }
      int fd = open(argv[i + 1], O_RDONLY);
      if (fd < 0) {
        perror("myshell: open");
        return -1;
      }
      dup2(fd, STDIN_FILENO);
      close(fd);
      for (int j = i; j < *argc - 2; j++)
        argv[j] = argv[j + 2];
      *argc -= 2;
      argv[*argc] = NULL;
      i--;
    }
  }
  return 0;
}

/* ─── Built-in handlers ─────────────────────────────────────── */
int builtin_cd(char *argv[]) {
  const char *dir = argv[1] ? argv[1] : getenv("HOME");
  if (chdir(dir) != 0)
    perror("myshell: cd");
  return 1;
}

int builtin_exit(char *argv[]) {
  int code = argv[1] ? atoi(argv[1]) : 0;
  history_free();
  printf("myshell: goodbye\n");
  exit(code);
}

int builtin_history(void) {
  history_print();
  return 1;
}

/* Returns 1 if command was a built-in, 0 otherwise */
int run_builtin(char *argv[], int argc) {
  if (!argv[0])
    return 0;
  if (strcmp(argv[0], "cd") == 0)
    return builtin_cd(argv);
  if (strcmp(argv[0], "exit") == 0)
    return builtin_exit(argv);
  if (strcmp(argv[0], "history") == 0)
    return builtin_history();
  (void)argc;
  return 0;
}

/* ─── External command execution ────────────────────────────── */
void run_external(char *argv[], int argc, int background) {
  pid_t pid = fork();

  if (pid < 0) {
    perror("myshell: fork");
    return;
  }

  if (pid == 0) {
    /* ── child ── */
    if (setup_redirection(argv, &argc) < 0)
      _exit(1);

    execvp(argv[0], argv);

    /* execvp only returns on failure */
    fprintf(stderr, "myshell: %s: %s\n", argv[0], strerror(errno));
    _exit(127); /* 127 = "command not found" convention */
  }

  /* ── parent ── */
  if (background) {
    printf("[bg] started PID %d\n", pid);
    bg_add(pid);
  } else {
    int status;
    waitpid(pid, &status, 0);
    if (WIFEXITED(status)) {
      int code = WEXITSTATUS(status);
      if (code != 0)
        printf("myshell: exit status %d\n", code);
    } else if (WIFSIGNALED(status)) {
      printf("myshell: killed by signal %d\n", WTERMSIG(status));
    }
  }
}

/* ─── Main loop ─────────────────────────────────────────────── */
int main(void) {
  char line[MAX_INPUT];
  char *argv[MAX_ARGS];
  int background;

  while (1) {
    /* reap any finished background jobs before each prompt */
    bg_reap();

    printf(PROMPT);
    fflush(stdout);

    if (!fgets(line, sizeof(line), stdin)) {
      /* EOF (Ctrl-D) */
      printf("\n");
      break;
    }

    /* strip trailing newline */
    line[strcspn(line, "\n")] = '\0';

    /* skip blank lines */
    if (line[0] == '\0')
      continue;

    /* record in history */
    history_add(line);

    /* tokenize */
    int argc = tokenize(line, argv, &background);
    if (argc == 0)
      continue;

    /* built-in? */
    if (run_builtin(argv, argc))
      continue;

    /* external command */
    run_external(argv, argc, background);
  }

  history_free();
  return 0;
}
