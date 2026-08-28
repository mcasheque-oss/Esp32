#pragma once

#include <stddef.h>

/* A shell command: a name, a one-line help, and a handler.
 * argc/argv follow the usual convention: argv[0] is the command name. */
typedef struct shell_cmd {
    const char *name;
    const char *help;
    int (*handler)(int argc, char **argv);
} shell_cmd_t;

/* Register a command. Returns 0 on success. */
int shell_register(const shell_cmd_t *cmd);

/* Run one command line (parsed into argv by the caller). */
int shell_exec(int argc, char **argv);

/* Print help for all registered commands. */
void shell_print_help(void);

/* Return value compatible with shell_cmd_t.handler (int). */
int help_cmd(int argc, char **argv);

/* Number of registered commands. */
size_t shell_cmd_count(void);
