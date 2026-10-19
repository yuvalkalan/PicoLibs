#include <stdio.h>
#include "pico/stdlib.h"
#include "BMI270.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint SDA_PIN = 4;
    const uint SCL_PIN = 5;

    printf("Initializing BMI270 on I2C0 (SDA: %u, SCL: %u)...\n", SDA_PIN, SCL_PIN);

    BMI270 imu(i2c0, SDA_PIN, SCL_PIN, 0x68);

    if (!imu.init())
    {
        printf("ERROR: BMI270 initialization failed. Check wiring and pull-ups!\n");
        while (true)
        {
            tight_loop_contents();
        }
    }

    printf("BMI270 initialized successfully.\n");
    printf("Place vehicle on a flat, stationary surface for calibration...\n");

    imu.calibrate(500);

    printf("Calibration complete. Streaming attitude and body rates at 100 Hz:\n");

    while (true)
    {
        if (imu.update())
        {
            IMUData data = imu.getData();

            printf("Attitude: Roll = %6.1f deg, Pitch = %6.1f deg | "
                   "Rates: R = %6.1f, P = %6.1f, Y = %6.1f dps | "
                   "Acc: [%.2f, %.2f, %.2f] G\n",
                   data.roll_deg, data.pitch_deg,
                   data.roll_rate_dps, data.pitch_rate_dps, data.yaw_rate_dps,
                   data.acc_x, data.acc_y, data.acc_z);
        }

        sleep_ms(10); // ~100 Hz output rate
    }

    return 0;
}
