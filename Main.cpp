#include "pico/stdlib.h"
#include "ST7789.h"
#include <stdio.h>

using namespace ST7789Colors;

// Pin assignments for standard ST7789 display without CS or MISO
// (Common breakout pins: VCC, GND, SCL, SDA, RES, DC, BLK)
const uint PIN_SCK = 18;  // SPI0 SCK  (SCL)
const uint PIN_MOSI = 19; // SPI0 MOSI (SDA)
const uint PIN_DC = 21;   // Data / Command selection
const uint PIN_RST = 20;  // Display Reset (optional, or PIN_UNUSED)
const uint PIN_BL = 22;   // Backlight enable (optional, or PIN_UNUSED)

int main()
{
    stdio_init_all();
    sleep_ms(2000);
    printf("ST7789 Display Example starting...\n");

    // Construct ST7789 without CS or MISO pins (default behavior)
    ST7789 display(spi0, PIN_SCK, PIN_MOSI, PIN_DC, PIN_RST, PIN_BL, 240, 240);

    // Initialize peripherals, SPI, DMA, and display controller
    display.init();

    // 1. Initial full-screen draw
    display.clear(BLACK);
    display.draw_rect(0, 0, 240, 240, BLUE);
    display.draw_rect(2, 2, 236, 236, CYAN);

    display.draw_string(24, 20, "ST7789 PicoLibs", WHITE, BLACK, 2);
    display.draw_string(30, 48, "DMA & Dirty Rect", GREEN, BLACK, 1);

    display.fill_circle(60, 100, 25, RED);
    display.draw_circle(60, 100, 28, YELLOW);

    display.fill_rect(130, 75, 50, 50, MAGENTA);
    display.draw_rect(128, 73, 54, 54, WHITE);

    // Test 1-bit monochrome bitmap like Arduino tft.drawBitmap
    static const uint8_t heart8x8[] = {
        0x66, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C, 0x18, 0x00};
    display.draw_bitmap(90, 130, heart8x8, 8, 8, RED);
    display.draw_bitmap(105, 130, heart8x8, 8, 8, RED, WHITE);

    // Push initial screen to display via DMA
    display.update();
    display.wait_for_update();

    printf("Initial frame sent via DMA.\n");

    // 2. Demonstration of updating ONLY changed rectangular areas
    int counter = 0;
    int ball_x = 30;
    int ball_y = 170;
    int ball_vx = 3;

    while (true)
    {

        // Move ball
        ball_x += ball_vx;
        if (ball_x > 210 || ball_x < 30)
        {
            ball_vx = -ball_vx;
        }

        // Draw new ball position (modifies only 24x24 rectangle)
        display.fill_circle(ball_x, ball_y, 10, ORANGE);

        // Update counter text (modifies only text rectangle)
        char text_buf[32];
        snprintf(text_buf, sizeof(text_buf), "Frame: %d", counter++);
        display.draw_string(30, 210, text_buf, YELLOW, BLACK, 2);

        // Initiate non-blocking update
        // Only the dirty bounding rectangle containing the changed pixels is transmitted!
        // If an update is called while a previous DMA transfer is running, it will be safely ignored.
        display.wait_for_update();
        display.update();

        // Erase old ball position (modifies only 24x24 rectangle)
        display.fill_circle(ball_x, ball_y, 10, BLACK);
    }

    return 0;
}
