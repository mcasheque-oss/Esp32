#include "shell.h"

#include <stdio.h>
#include <string.h>

/* Fixed-size command table: keeps the firmware lean and flat (no heap churn). */
#ifndef SHELL_MAX_CMDS
#define SHELL_MAX_CMDS 32
#endif

static const shell_cmd_t *g_cmds[SHELL_MAX_CMDS];
static size_t g_ncmds = 0;

int shell_register(const shell_cmd_t *cmd)
{
    if (!cmd || !cmd->name || g_ncmds >= SHELL_MAX_CMDS) {
        return -1;
    }
    g_cmds[g_ncmds++] = cmd;
    return 0;
}

const shell_cmd_t *shell_find(const char *name)
{
    for (size_t i = 0; i < g_ncmds; i++) {
        if (strcmp(g_cmds[i]->name, name) == 0) {
            return g_cmds[i];
        }
    }
    return NULL;
}

int shell_exec(int argc, char **argv)
{
    if (argc < 1) {
        return -1;
    }
    const shell_cmd_t *cmd = shell_find(argv[0]);
    if (!cmd) {
        printf("shell: unknown command '%s'\n", argv[0]);
        shell_print_help();
        return -1;
    }
    return cmd->handler(argc, argv);
}

void shell_print_help(void)
{
    printf("commands:\n");
    for (size_t i = 0; i < g_ncmds; i++) {
        printf("  %-12s %s\n", g_cmds[i]->name, g_cmds[i]->help);
    }
}

int help_cmd(int argc, char **argv)
{
    (void)argc; (void)argv;
    shell_print_help();
    return 0;
}

size_t shell_cmd_count(void)
{
    return g_ncmds;
}
