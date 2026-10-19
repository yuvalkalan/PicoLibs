#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/rtc.h"
#include "NEO6.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint UART_TX_PIN = 0; // GPIO 0 connected to GPS module RX
    const uint UART_RX_PIN = 1; // GPIO 1 connected to GPS module TX
    const uint BAUDRATE    = 9600;

    printf("Starting NEO-6M GPS interrupt-driven receiver example on UART0...\n");

    NEO6 gps(uart0, BAUDRATE, UART_TX_PIN, UART_RX_PIN);

    printf("NEO-6M driver initialized. Waiting for satellite lock...\n");

    uint32_t last_display_ms = to_ms_since_boot(get_absolute_time());

    while (true)
    {
        // Poll mailbox updates (ISR handles byte streaming in the background)
        gps.update();

        uint32_t now_ms = to_ms_since_boot(get_absolute_time());

        // Print telemetry once per second
        if (now_ms - last_display_ms >= 1000)
        {
            last_display_ms = now_ms;

            if (gps.is_valid())
            {
                datetime_t t = gps.get_datetime();

                printf("[GPS 3D FIX] UTC: %04d-%02d-%02d %02d:%02d:%02d | "
                       "Lat: %10.6f, Lon: %10.6f | Alt: %d m | "
                       "Speed: %5.1f km/h | Heading: %5.1f deg | Sats: %u\n",
                       t.year, t.month, t.day, t.hour, t.min, t.sec,
                       gps.get_latitude(), gps.get_longitude(),
                       gps.get_altitude(), gps.get_speed_kmh(),
                       gps.get_direction(), gps.get_sat_counter());
            }
            else
            {
                printf("[SEARCHING] Satellites in view/tracked: %u (Acquiring lock...)\n",
                       gps.get_sat_counter());
            }
        }

        sleep_ms(10);
    }

    return 0;
}
