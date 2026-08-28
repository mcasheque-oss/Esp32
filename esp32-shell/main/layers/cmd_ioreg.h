#pragma once

/* Layer 0: raw memory-mapped register access.
 *
 * Examples:
 *   ioreg read 0x3FF44004        -> read a GPIO register
 *   ioreg write 0x3FF44004 0x1   -> write to it (unguarded)
 *   ioreg info                   -> known peripheral base addresses
 */
int cmd_ioreg(int argc, char **argv);