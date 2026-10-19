#include <stdio.h>
#include "pico/stdlib.h"
#include "ADS1115.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint SDA_PIN = 4;
    const uint SCL_PIN = 5;
    const uint BAUDRATE = 400000; // 400 kHz

    printf("Initializing ADS1115 ADC on I2C0 (SDA: %u, SCL: %u)...\n", SDA_PIN, SCL_PIN);

    ADS1115 adc(i2c0, SDA_PIN, SCL_PIN, BAUDRATE, ADS1115_ADDRESS_GND);
    adc.init();

    // Configure +/- 4.096V input range and 128 SPS
    adc.set_gain(ADS1115::PGA_4_096V);
    adc.set_data_rate(ADS1115::RATE_128_SPS);
    adc.set_mode(ADS1115::MODE_SINGLE_SHOT);

    printf("ADS1115 initialized successfully. Starting conversion loop...\n");

    while (true)
    {
        // 1. Read Single-Ended Channel 0
        int16_t raw_ch0 = adc.read_single_ended(0);
        float volts_ch0 = adc.compute_volts(raw_ch0);

        // 2. Read Single-Ended Channel 1
        int16_t raw_ch1 = adc.read_single_ended(1);
        float volts_ch1 = adc.compute_volts(raw_ch1);

        // 3. Read Differential Channel Pair (AIN0 - AIN1)
        int16_t raw_diff = adc.read_differential(ADS1115::MUX_DIFF_AIN0_AIN1);
        float volts_diff = adc.compute_volts(raw_diff);

        printf("AIN0: %6d counts (%.4f V) | AIN1: %6d counts (%.4f V) | DIFF(0-1): %6d counts (%.4f V)\n",
               raw_ch0, volts_ch0, raw_ch1, volts_ch1, raw_diff, volts_diff);

        sleep_ms(500);
    }

    return 0;
}
