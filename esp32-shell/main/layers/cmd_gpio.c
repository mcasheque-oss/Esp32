#include "cmd_gpio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"

#define PIN_MIN 0
#define PIN_MAX 39

static void usage(void)
{
    printf("usage: gpio set <pin> <HIGH|LOW>\n"
           "       gpio get <pin>\n"
           "       gpio toggle <pin>\n"
           "       gpio mode <pin> <in|out>\n");
}

static int parse_pin(const char *s, gpio_num_t *out)
{
    long v = strtol(s, NULL, 10);
    if (v < PIN_MIN || v > PIN_MAX) {
        printf("gpio: pin %ld out of range [%d..%d]\n", v, PIN_MIN, PIN_MAX);
        return -1;
    }
    *out = (gpio_num_t)v;
    return 0;
}

int cmd_gpio(int argc, char **argv)
{
    if (argc < 2) { usage(); return -1; }

    if (strcmp(argv[1], "mode") == 0) {
        if (argc < 4) { usage(); return -1; }
        gpio_num_t pin;
        if (parse_pin(argv[2], &pin)) return -1;
        if (strcmp(argv[3], "in") == 0) {
            gpio_set_direction(pin, GPIO_MODE_INPUT);
            printf("pin %d -> input\n", pin);
        } else if (strcmp(argv[3], "out") == 0) {
            gpio_set_direction(pin, GPIO_MODE_OUTPUT);
            printf("pin %d -> output\n", pin);
        } else { usage(); return -1; }
        return 0;
    }

    if (strcmp(argv[1], "set") == 0) {
        if (argc < 4) { usage(); return -1; }
        gpio_num_t pin;
        if (parse_pin(argv[2], &pin)) return -1;
        gpio_set_direction(pin, GPIO_MODE_OUTPUT);
        int level = (strcmp(argv[3], "HIGH") == 0);
        gpio_set_level(pin, level);
        printf("pin %d -> %s\n", pin, level ? "HIGH" : "LOW");
        return 0;
    }

    if (strcmp(argv[1], "get") == 0) {
        if (argc < 3) { usage(); return -1; }
        gpio_num_t pin;
        if (parse_pin(argv[2], &pin)) return -1;
        gpio_set_direction(pin, GPIO_MODE_INPUT);
        printf("pin %d = %s\n", pin, gpio_get_level(pin) ? "HIGH" : "LOW");
        return 0;
    }

    if (strcmp(argv[1], "toggle") == 0) {
        if (argc < 3) { usage(); return -1; }
        gpio_num_t pin;
        if (parse_pin(argv[2], &pin)) return -1;
        gpio_set_direction(pin, GPIO_MODE_OUTPUT);
        int lvl = !gpio_get_level(pin);
        gpio_set_level(pin, lvl);
        printf("pin %d -> %s\n", pin, lvl ? "HIGH" : "LOW");
        return 0;
    }

    usage();
    return -1;
}