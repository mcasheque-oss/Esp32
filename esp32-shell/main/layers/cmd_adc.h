#pragma once

/* Layer 1: ADC sampling.
 *
 * Examples:
 *   adc read 34        -> read voltage on pin 34 (in mV)
 */
int cmd_adc(int argc, char **argv);