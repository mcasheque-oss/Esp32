#include "cmd_adc.h"

#include <stdio.h>
#include <stdlib.h>

#include "driver/adc.h"
#include "esp_adc_cal.h"

static const adc1_channel_t kPinToChan[] = {
    /* ESP32 ADC1 pins: 32->ch4, 33->ch5, 34->ch6, 35->ch7, 36->ch0, 37->ch1, 38->ch2, 39->ch3 */
    [36] = ADC1_CHANNEL_0, [37] = ADC1_CHANNEL_1, [38] = ADC1_CHANNEL_2,
    [39] = ADC1_CHANNEL_3, [32] = ADC1_CHANNEL_4, [33] = ADC1_CHANNEL_5,
    [34] = ADC1_CHANNEL_6, [35] = ADC1_CHANNEL_7,
};

int cmd_adc(int argc, char **argv)
{
    if (argc < 3 || strcmp(argv[1], "read") != 0) {
        printf("usage: adc read <pin>   (default attenuation 11dB, ~150-2450 mV)\n");
        return -1;
    }
    long pin = strtol(argv[2], NULL, 10);
    if (pin < 0 || pin > 39 || !kPinToChan[pin]) {
        printf("adc: pin %ld has no ADC1 channel\n", pin);
        return -1;
    }
    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(kPinToChan[pin], ADC_ATTEN_DB_11);

    /* calibrated reading into millivolts */
    esp_adc_cal_characteristics_t chars;
    esp_adc_cal_characterize(ADC_UNIT_1, ADC_ATTEN_DB_11, ADC_WIDTH_BIT_12, 0, &chars);
    uint32_t raw = adc1_get_raw(kPinToChan[pin]);
    uint32_t mv = esp_adc_cal_raw_to_voltage(raw, &chars);

    printf("pin %ld = %u mV (raw %u)\n", pin, mv, raw);
    return 0;
}