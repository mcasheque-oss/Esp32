#include "cmd_ioreg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* ESP32 peripheral base addresses (ESP32 / ESP32-S3 differ; keep a registry).
 * This is the "registry" that keeps raw access honest and searchable. */
typedef struct { const char *name; uint32_t addr; } reg_map_t;

static const reg_map_t g_regs[] = {
    { "GPIO",   0x3FF44000 },
    { "RTC_IO", 0x3FF48400 },
    { "UART0",  0x3FF40000 },
    { "I2C0",   0x3FF53000 },
    { "SPI1",   0x3FF42000 },
    { "TIMG0",  0x3FF5F000 },
};
#define NREGS (sizeof(g_regs) / sizeof(g_regs[0]))

static void usage(void)
{
    printf("usage: ioreg read <addr|name[:offset]>\n"
           "       ioreg write <addr|name[:offset]> <value>\n"
           "       ioreg info\n");
}

static const char *resolve(const char *s, uint32_t *out)
{
    /* accept a hex address or a name[:offset] from the registry */
    char buf[32];
    size_t n = strlen(s);
    if (n >= sizeof(buf)) return "name too long";
    memcpy(buf, s, n + 1);

    char *colon = strchr(buf, ':');
    const char *rest = NULL;
    if (colon) {
        *colon = '\0';
        rest = colon + 1;
    }
    for (size_t i = 0; i < NREGS; i++) {
        if (strcmp(buf, g_regs[i].name) == 0) {
            uint32_t base = g_regs[i].addr;
            if (rest) base += (uint32_t)strtoul(rest, NULL, 0);
            *out = base;
            return NULL;
        }
    }
    /* not a registered name -> try a bare hex address */
    *out = (uint32_t)strtoul(buf, NULL, 0);
    return NULL;
}

int cmd_ioreg(int argc, char **argv)
{
    if (argc < 2) { usage(); return -1; }

    if (strcmp(argv[1], "info") == 0) {
        for (size_t i = 0; i < NREGS; i++)
            printf("  %-8s 0x%08X\n", g_regs[i].name, g_regs[i].addr);
        return 0;
    }

    if (argc < 3) { usage(); return -1; }

    uint32_t addr;
    const char *err = resolve(argv[2], &addr);
    if (err) { printf("ioreg: %s\n", err); return -1; }

    if (strcmp(argv[1], "read") == 0) {
        volatile uint32_t *p = (volatile uint32_t *)addr;
        printf("%s = 0x%08X (%u)\n", argv[2], *p, *p);
        return 0;
    }

    if (strcmp(argv[1], "write") == 0) {
        if (argc < 4) { usage(); return -1; }
        uint32_t val = (uint32_t)strtoul(argv[3], NULL, 0);
        volatile uint32_t *p = (volatile uint32_t *)addr;
        *p = val;
        printf("wrote 0x%08X to %s\n", val, argv[2]);
        return 0;
    }

    usage();
    return -1;
}