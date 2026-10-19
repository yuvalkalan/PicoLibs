#include <stdio.h>
#include "pico/stdlib.h"
#include "WS2812.h"

using namespace WS2812Colors;

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint DATA_PIN = 16; // GPIO 16 connected to WS2812 DIN
    const uint NUM_LEDS = 8;  // 8 addressable RGB pixels

    printf("Initializing WS2812 strip on PIO1, SM0, Pin %u (%u LEDs)...\n", DATA_PIN, NUM_LEDS);

    WS2812 strip(pio1, 0, DATA_PIN, NUM_LEDS);
    strip.init();

    printf("WS2812 driver initialized with non-blocking DMA transfer.\n");

    WS2812::RGB palette[] = {
        RED, ORANGE, YELLOW, GREEN, CYAN, BLUE, PURPLE, WHITE
    };
    const uint palette_size = sizeof(palette) / sizeof(palette[0]);

    uint step = 0;
    while (true)
    {
        // Shift colors across the strip
        for (uint i = 0; i < NUM_LEDS; i++)
        {
            strip.set_pixel_color(i, palette[(i + step) % palette_size]);
        }

        // Trigger non-blocking DMA refresh
        strip.show();

        step++;
        sleep_ms(150);
    }

    return 0;
}
