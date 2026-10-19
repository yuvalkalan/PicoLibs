#include <stdio.h>
#include "pico/stdlib.h"
#include "DShot600.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint MOTOR_PIN = 2; // GPIO 2 connected to ESC signal line

    printf("Initializing DShot600 on PIO0, SM0, Pin %u...\n", MOTOR_PIN);

    // Initialize DShot controller on pio0, state machine 0
    DShot600 motor(pio0, 0, MOTOR_PIN);
    motor.init();

    // Start sending disarm frame (throttle 0)
    motor.set_throttle(DShot600::Cmd::MOTOR_STOP);
    motor.start();

    printf("Waiting 2.5s for ESC initialization chimes...\n");
    sleep_ms(2500);

    // Command the motor coils to beep (useful for crash locator)
    printf("Sending audio beep commands...\n");
    for (int i = 0; i < 6; i++) // DShot special commands must be repeated
    {
        motor.set_throttle(DShot600::Cmd::BEEP1, true);
        sleep_ms(1);
    }
    sleep_ms(1000);

    // Spin motor at minimum throttle (0%)
    printf("Spinning motor at MIN_THROTTLE (48 counts)...\n");
    motor.set_throttle(DShot600::Cmd::MIN_THROTTLE);
    sleep_ms(2000);

    // Ramp throttle up to ~25%
    printf("Ramping throttle up from 48 to 500...\n");
    for (uint16_t t = DShot600::Cmd::MIN_THROTTLE; t <= 500; t += 10)
    {
        motor.set_throttle(t);
        sleep_ms(30);
    }

    sleep_ms(1000);

    // Ramp throttle back down
    printf("Ramping throttle down to MIN_THROTTLE...\n");
    for (uint16_t t = 500; t >= DShot600::Cmd::MIN_THROTTLE; t -= 10)
    {
        motor.set_throttle(t);
        sleep_ms(30);
    }

    // Disarm and stop DMA
    printf("Disarming and stopping motor...\n");
    motor.set_throttle(DShot600::Cmd::MOTOR_STOP);
    sleep_ms(500);
    motor.stop();

    printf("Motor stopped.\n");
    while (true)
    {
        tight_loop_contents();
    }

    return 0;
}
