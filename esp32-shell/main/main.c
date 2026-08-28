#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_vfs_dev.h"
#include "driver/uart.h"

#include "shell/shell.h"
#include "sched/sched.h"
#include "script/script.h"

#include "layers/cmd_ioreg.h"
#include "layers/cmd_gpio.h"
#include "layers/cmd_adc.h"
#include "layers/cmd_led.h"

static const shell_cmd_t s_help = { "help", "show this help", help_cmd };
static const shell_cmd_t s_ioreg = { "ioreg", "raw register read/write (layer 0)", cmd_ioreg };
static const shell_cmd_t s_gpio  = { "gpio",  "gpio set/get/toggle/mode (layer 1)", cmd_gpio };
static const shell_cmd_t s_adc   = { "adc",   "adc read <pin> (layer 1)", cmd_adc };
static const shell_cmd_t s_led   = { "led",   "led on/off/blink/breath (layer 2)", cmd_led };
static const shell_cmd_t s_script = { "script", "run scripted command sequence", cmd_script };
static const shell_cmd_t s_wait  = { "wait",   "wait <ms> (script support)", cmd_wait };

/* Optional background task: demonstrates the scheduler coexisting with the shell. */
static sched_task_t s_heartbeat;

static void heartbeat_fn(void *arg)
{
    (void)arg;
    printf("[sched] heartbeat tick (%u ms)\n", (unsigned)esp_timer_get_time() / 1000);
}

static void register_commands(void)
{
    shell_register(&s_help);
    shell_register(&s_ioreg);
    shell_register(&s_gpio);
    shell_register(&s_adc);
    shell_register(&s_led);
    shell_register(&s_script);
    shell_register(&s_wait);
}

/* ---- UART console (lean, non-blocking, no line_edit dependency) ---- */

#define CONSOLE_UART UART_NUM_0
#define LINE_BUF_MAX 128

static int console_poll_line(char *buf, size_t max)
{
    /* Non-blocking byte read; -1 / EOF when nothing available.
     * This keeps the shell loop responsive so background tasks still run. */
    char c;
    static size_t n = 0;
    int got = uart_read_bytes(CONSOLE_UART, (uint8_t *)&c, 1, 0);
    if (got <= 0) {
        return -1;
    }
    if (c == '\r' || c == '\n') {
        if (n == 0) return -1;        /* drop empty lines */
        buf[n] = '\0';
        n = 0;
        return (int)strlen(buf);
    }
    if (c == 0x7F || c == '\b') {     /* backspace */
        if (n > 0) { n--; printf("\b \b"); }
    } else if (n < max - 1) {
        buf[n++] = c;
    }
    return -1;
}

static void shell_loop(void)
{
    char line[LINE_BUF_MAX];

    printf("\nESP32-Shell — booted %u. Type `help`.\n", (unsigned)esp_get_free_heap_size());
    printf("esp32> ");
    fflush(stdout);

    while (1) {   /* single loop: read commands AND run background tasks */
        int len = console_poll_line(line, sizeof(line));
        if (len >= 0) {
            char *argv[16];
            int argc = 0;
            char *save = NULL;
            for (char *tok = strtok_r(line, " \t", &save); tok; tok = strtok_r(NULL, " \t", &save)) {
                if (argc < 16) argv[argc++] = tok;
            }
            if (argc > 0) {
                shell_exec(argc, argv);
                printf("esp32> ");       /* machine-readable prompt for host bridges */
                fflush(stdout);
            }
        }
        sched_run((unsigned)(esp_timer_get_time() / 1000));
    }
}

void app_main(void)
{
    register_commands();

    /* heartbeat every 2 s as a demo of the cooperative scheduler */
    s_heartbeat.name = "heartbeat";
    s_heartbeat.interval_ms = 2000;
    s_heartbeat.fn = heartbeat_fn;
    sched_add(&s_heartbeat);

    shell_loop();   /* never returns */
    for (;;) vTaskDelay(portMAX_DELAY);
}