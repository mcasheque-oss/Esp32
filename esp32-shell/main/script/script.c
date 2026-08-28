#include "script/script.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "shell/shell.h"

/* Layer 3: tiny sequence language.
 * `script "led on; wait 500; led off; wait 500" repeat 3`
 * Demo only: splits on ';', runs each command through the same shell_exec.
 */
#define MAX_STEPS 16
#define MAX_CMD   64

static int run_sequence(const char *prog, int repeat)
{
    char **steps = calloc(MAX_STEPS, sizeof(char *));
    if (!steps) { printf("script: oom\n"); return -1; }

    char *copy = strdup(prog);
    if (!copy) { free(steps); printf("script: oom\n"); return -1; }

    int n = 0;
    char *save = NULL;
    for (char *tok = strtok_r(copy, ";", &save); tok && n < MAX_STEPS; tok = strtok_r(NULL, ";", &save)) {
        /* trim spaces */
        while (*tok == ' ') tok++;
        size_t len = strlen(tok);
        while (len && tok[len-1] == ' ') tok[--len] = '\0';
        if (strlen(tok)) steps[n++] = tok;
    }

    for (int r = 0; r < repeat; r++) {
        for (int i = 0; i < n; i++) {
            char argv_buf[MAX_CMD];
            snprintf(argv_buf, sizeof(argv_buf), "%s", steps[i]);
            char *a[16]; int ac = 0;
            char *s2 = NULL;
            for (char *t = strtok_r(argv_buf, " \t", &s2); t && ac < 16; t = strtok_r(NULL, " \t", &s2))
                a[ac++] = t;
            if (ac) shell_exec(ac, a);
            vTaskDelay(pdMS_TO_TICKS(10));   /* yield to the cooperative loop */
        }
    }

    free(copy);
    free(steps);
    printf("script: done (%d runs)\n", repeat);
    return 0;
}

int cmd_wait(int argc, char **argv)
{
    if (argc < 2) { printf("usage: wait <ms>\n"); return -1; }
    unsigned ms = (unsigned)strtoul(argv[1], NULL, 10);
    vTaskDelay(pdMS_TO_TICKS(ms));
    return 0;
}

int cmd_script(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: script \"cmd; cmd; ...\" [repeat N]\n");
        return -1;
    }
    int repeat = 1;
    int end = argc;

    /* consume trailing "repeat N" (option, but if present it must be last) */
    if (argc >= 4 && strcmp(argv[argc-2], "repeat") == 0) {
        repeat = atoi(argv[argc-1]);
        end = argc - 2;
    }

    /* Rejoin argv[1..end) with spaces, stripping surrounding quotes.
     * The UART tokenizer splits on spaces, so `script "a; b" repeat 2`
     * arrives as multiple tokens; joining reconstructs the sequence. */
    char prog[256] = "";
    for (int i = 1; i < end; i++) {
        size_t tlen = strlen(argv[i]);
        char tmp[64];
        if (tlen >= 2 && ((argv[i][0] == '"' && argv[i][tlen-1] == '"') ||
                          (argv[i][0] == '\'' && argv[i][tlen-1] == '\''))) {
            memcpy(tmp, argv[i] + 1, tlen - 2);
            tmp[tlen - 2] = '\0';
        } else {
            memcpy(tmp, argv[i], tlen + 1);
        }
        size_t used = strlen(prog);
        if (used) { prog[used++] = ' '; prog[used] = '\0'; }
        strncat(prog, tmp, sizeof(prog) - strlen(prog) - 1);
    }
    return run_sequence(prog, repeat);
}