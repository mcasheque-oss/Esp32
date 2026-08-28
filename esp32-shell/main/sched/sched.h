#pragma once

/* Minimal cooperative task list — the "kernel-ish" part done in ~40 lines.
 * No processes, no isolation (see README: that would fight raw access).
 * Just round-robin callbacks that get a time slice on the main loop. */

typedef struct sched_task {
    const char *name;
    unsigned interval_ms;       /* run at most once per interval */
    void (*fn)(void *arg);
    void *arg;
    unsigned next_ms;           /* runtime state, zero-initialized */
} sched_task_t;

/* Add a task. Returns slot index or -1 if full. */
int sched_add(sched_task_t *t);

/* Call once each main-loop iteration; runs due tasks. */
void sched_run(unsigned now_ms);