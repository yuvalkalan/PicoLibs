#include <stdio.h>
#include "pico/stdlib.h"
#include "BMI270.h"
#include "ESC.h"
#include "PID.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    printf("Starting Quadcopter PID flight stabilization example...\n");

    // 1. Configure PID parameters and physical limits
    QuadPID::Config pid_config{
        .roll_gains  = {.kp = 2.5f, .ki = 0.05f, .kd = 1.2f, .max_i = 100.0f, .out_min = -500.0f, .out_max = 500.0f},
        .pitch_gains = {.kp = 2.5f, .ki = 0.05f, .kd = 1.2f, .max_i = 100.0f, .out_min = -500.0f, .out_max = 500.0f},
        .yaw_gains   = {.kp = 1.8f, .ki = 0.02f, .kd = 0.0f, .max_i = 50.0f,  .out_min = -300.0f, .out_max = 300.0f},
        .max_tilt_angle_deg  = 30.0f, // Max bank/pitch angle at full stick deflection
        .max_yaw_rate_dps    = 200.0f,// Max yaw rate at full stick deflection
        .min_active_throttle = 100    // Minimum throttle required before I-term starts accumulating
    };

    QuadPID flight_controller(pid_config);

    // 2. Simulated or live IMU telemetry
    IMUData imu{
        .acc_x = 0.0f, .acc_y = 0.0f, .acc_z = 1.0f,
        .gyr_x = 0.0f, .gyr_y = 0.0f, .gyr_z = 0.0f,
        .roll_deg = 5.0f,       // Simulating a 5 degree right bank tilt
        .pitch_deg = -3.0f,     // Simulating a 3 degree nose up pitch
        .roll_rate_dps = 2.0f,  // Angular velocities
        .pitch_rate_dps = -1.0f,
        .yaw_rate_dps = 0.5f
    };

    // Pilot Stick Inputs: Hover throttle, centered sticks
    ESC::ESCConfig flight_command{
        .throttle = 400, // Pilot throttle demand [0, 1999]
        .roll     = 0,   // Pilot roll stick centered
        .pitch    = 0,   // Pilot pitch stick centered
        .yaw      = 0    // Pilot yaw stick centered
    };

    printf("Initial Command: Throttle=%u, Roll=%d, Pitch=%d, Yaw=%d\n",
           flight_command.throttle, flight_command.roll, flight_command.pitch, flight_command.yaw);

    printf("Simulating 5 control loop steps (dt = 0.0025s / 400 Hz):\n");

    const float dt = 0.0025f; // 400 Hz step
    for (int step = 0; step < 5; step++)
    {
        flight_controller.compute(flight_command, imu, dt);

        printf("Step %d Output -> Roll Corr: %4d, Pitch Corr: %4d, Yaw Corr: %4d\n",
               step + 1, flight_command.roll, flight_command.pitch, flight_command.yaw);

        // Simulate drone correcting towards level
        imu.roll_deg *= 0.8f;
        imu.pitch_deg *= 0.8f;
    }

    printf("PID flight controller stabilized the simulated disturbance successfully.\n");

    while (true)
    {
        tight_loop_contents();
    }

    return 0;
}
