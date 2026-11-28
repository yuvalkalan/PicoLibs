#include <stdio.h>
#include "pico/stdlib.h"
#include "Button.h"

// Controller joystick button pins (e.g. K-SILVER JS16 PRO TMR thumbstick L3/R3 switches)
constexpr uint LEFT_BUTTON_PIN = 15;
constexpr uint RIGHT_BUTTON_PIN = 16;

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    printf("Button Library Interrupt-Driven Example Starting...\n");

    // Initialize left and right buttons (active-low with internal pull-up enabled by default)
    Button left_button(LEFT_BUTTON_PIN);
    Button right_button(RIGHT_BUTTON_PIN);

    while (true)
    {
        // Non-blocking event retrieval from background interrupt mailbox
        Button::Event left_ev = left_button.get_event();
        if (left_ev != Button::Event::NONE)
        {
            printf("[LEFT BUTTON  (GPIO %u)] Event: %s\n",
                   left_button.get_pin(),
                   Button::event_to_string(left_ev));
        }

        Button::Event right_ev = right_button.get_event();
        if (right_ev != Button::Event::NONE)
        {
            printf("[RIGHT BUTTON (GPIO %u)] Event: %s\n",
                   right_button.get_pin(),
                   Button::event_to_string(right_ev));
        }

        // Main loop is completely free for other tasks
        sleep_ms(10);
    }

    return 0;
}
