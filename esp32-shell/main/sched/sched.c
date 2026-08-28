#include "sched.h"

#ifndef SCHED_MAX
#define SCHED_MAX 8
#endif

static sched_task_t *g_tasks[SCHED_MAX];
static int g_n = 0;

int sched_add(sched_task_t *t)
{
    if (!t || g_n >= SCHED_MAX) return -1;
    t->next_ms = 0;
    g_tasks[g_n++] = t;
    return g_n - 1;
}

void sched_run(unsigned now_ms)
{
    for (int i = 0; i < g_n; i++) {
        sched_task_t *t = g_tasks[i];
        if (now_ms >= t->next_ms) {
            t->next_ms = now_ms + t->interval_ms;
            if (t->fn) t->fn(t->arg);
        }
    }
}