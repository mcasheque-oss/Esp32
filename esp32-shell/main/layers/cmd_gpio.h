#pragma once

/* Layer 1: peripheral driver abstraction.
 *
 * Examples:
 *   gpio set 2 HIGH
 *   gpio get 2
 *   gpio toggle 4
 *   gpio mode 2 out
 */
int cmd_gpio(int argc, char **argv);