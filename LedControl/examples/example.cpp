#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "LedControl.h"

LedControl g_led;

// Dedicated Core 1 task continuously running non-blocking LED updates
void core1_worker()
{
    while (true)
    {
        g_led.update();
        sleep_ms(5);
    }
}

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    printf("Starting LedControl multicore non-blocking example...\n");

    // Launch LED controller loop on Core 1
    multicore_launch_core1(core1_worker);

    printf("Phase 1: Slow Heartbeat Blink (1000ms period)\n");
    g_led.set_blink_speed(LED_BLINK_SLOW);
    sleep_ms(5000);

    printf("Phase 2: Fast Connection Progress Blink (500ms period)\n");
    g_led.set_blink_speed(LED_BLINK_FAST);
    sleep_ms(5000);

    printf("Phase 3: Rapid Alarm Strobe (100ms period)\n");
    g_led.set_blink_speed(100);
    sleep_ms(5000);

    printf("Phase 4: Returning to idle standby (1000ms period)\n");
    g_led.set_blink_speed(LED_BLINK_SLOW);

    int count = 0;
    while (true)
    {
        printf("Main application core 0 executing freely: tick %d\n", count++);
        sleep_ms(2000);
    }

    return 0;
}
