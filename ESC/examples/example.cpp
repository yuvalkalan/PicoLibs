#include <stdio.h>
#include "pico/stdlib.h"
#include "ESC.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    // Motor GPIO pin assignments for standard quadcopter configuration
    ESC::MotorsConfig motors_cfg{
        .pin1 = 2,    // Motor 1: Rear Left (CCW)
        .pin2 = 3,    // Motor 2: Front Left (CW)
        .pin3 = 6,    // Motor 3: Rear Right (CW)
        .pin4 = 7,    // Motor 4: Front Right (CCW)
        .pio  = pio0  // Shared hardware PIO block
    };

    printf("Initializing 4-channel ESC manager on PIO0 (Pins: %u, %u, %u, %u)...\n",
           motors_cfg.pin1, motors_cfg.pin2, motors_cfg.pin3, motors_cfg.pin4);

    ESC esc(motors_cfg);

    // Initialize all 4 DShot600 state machines and wait for ESC boot chimes
    printf("Arming ESCs (disarm signal at throttle 0)...\n");
    esc.init();
    printf("ESCs armed!\n");

    ESC::ESCConfig flight_cmd{
        .throttle = 150, // Idle spin
        .roll     = 0,
        .pitch    = 0,
        .yaw      = 0
    };

    printf("Spinning all 4 motors at idle (throttle: %u)...\n", flight_cmd.throttle);
    esc.update(flight_cmd);
    sleep_ms(3000);

    // Demonstrate Roll right (+roll -> Left motors speed up, Right motors slow down)
    printf("Applying Roll Right (+50)...\n");
    flight_cmd.roll = 50;
    esc.update(flight_cmd);
    sleep_ms(2000);
    flight_cmd.roll = 0;

    // Demonstrate Pitch forward (+pitch -> Rear motors speed up, Front motors slow down)
    printf("Applying Pitch Forward (+50)...\n");
    flight_cmd.pitch = 50;
    esc.update(flight_cmd);
    sleep_ms(2000);
    flight_cmd.pitch = 0;

    // Demonstrate Yaw clockwise (+yaw -> CCW motors speed up, CW motors slow down)
    printf("Applying Yaw Clockwise (+50)...\n");
    flight_cmd.yaw = 50;
    esc.update(flight_cmd);
    sleep_ms(2000);
    flight_cmd.yaw = 0;

    // Disarm
    printf("Stopping motors...\n");
    flight_cmd.throttle = 0;
    esc.update(flight_cmd);

    printf("Test complete.\n");
    while (true)
    {
        tight_loop_contents();
    }

    return 0;
}
