#include "cmd_led.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_rom_sys.h"

/* The onboard LED, most dev boards expose it on GPIO2 (ESP32) or GPIO8 (S3). */
#ifndef SHELL_LED_PIN
#define SHELL_LED_PIN 2
#endif

static gpio_num_t s_led = (gpio_num_t)SHELL_LED_PIN;

static void led_on(void)  { gpio_set_level(s_led, 1); }
static void led_off(void) { gpio_set_level(s_led, 0); }

static int led_init(void)
{
    gpio_set_direction(s_led, GPIO_MODE_OUTPUT);
    return 0;
}

int cmd_led(int argc, char **argv)
{
    led_init();

    if (argc < 2) {
        printf("usage: led on | off | blink <ms> [count] | breath [cycles]\n");
        return -1;
    }

    if (strcmp(argv[1], "on") == 0)  { led_on();  printf("led on\n");  return 0; }
    if (strcmp(argv[1], "off") == 0) { led_off(); printf("led off\n"); return 0; }

    if (strcmp(argv[1], "blink") == 0 && argc >= 3) {
        unsigned ms = (unsigned)strtoul(argv[2], NULL, 10);
        unsigned count = (argc >= 4) ? (unsigned)strtoul(argv[3], NULL, 10) : 0; /* 0 = infinite */
        printf("led blinking every %u ms", ms);
        if (count) printf(" (%u times)", count);
        printf("... press ^C to stop\n");
        unsigned i = 0;
        while (!count || i < count) {
            led_on();  esp_rom_delay_us(ms * 1000);
            led_off(); esp_rom_delay_us(ms * 1000);
            i++;
        }
        return 0;
    }

    if (strcmp(argv[1], "breath") == 0) {
        /* LEDC PWM fade — a "high-level" semantic on top of the same pin */
        unsigned cycles = (argc >= 3) ? (unsigned)strtoul(argv[2], NULL, 10) : 0; /* 0 = infinite */
        ledc_timer_config_t t = {
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .timer_num  = LEDC_TIMER_0,
            .duty_resolution = LEDC_TIMER_8_BIT,
            .freq_hz    = 5000,
            .clk_cfg    = LEDC_AUTO_CLK,
        };
        ledc_timer_config(&t);
        ledc_channel_config_t c = {
            .gpio_num   = s_led,
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel    = LEDC_CHANNEL_0,
            .intr_type  = LEDC_INTR_DISABLE,
            .timer_sel  = LEDC_TIMER_0,
            .duty       = 0,
            .hpoint     = 0,
        };
        ledc_channel_config(&c);
        printf("led breathing... press ^C to stop\n");
        unsigned cy = 0;
        while (!cycles || cy < cycles) {
            for (int d = 0; d <= 255; d++) { ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, d); ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0); esp_rom_delay_us(5000); }
            for (int d = 255; d >= 0; d--) { ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, d); ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0); esp_rom_delay_us(5000); }
            cy++;
        }
        return 0;
    }

    printf("usage: led on | off | blink <ms> [count] | breath [cycles]\n");
    return -1;
}