#pragma once

#include "hardware/gpio.h"
#include <pico/time.h>
#include "pico/mutex.h"

#define LED_BLINK_SLOW 1000
#define LED_BLINK_FAST 500

/**
 * @brief Thread-safe non-blocking onboard LED blinking and activity indicator.
 * 
 * Uses Raspberry Pi Pico mutex protection and absolute timer queries to blink
 * the onboard LED (PICO_DEFAULT_LED_PIN) at configurable intervals without blocking.
 */
class LedControl
{
private:
    uint32_t blink_speed_ms;
    bool is_on;
    volatile absolute_time_t last_blink_time;

private:
    /** @brief Inverts the LED output state on the GPIO pin. */
    void toggle();

public:
    /**
     * @brief Constructs an LedControl instance and initializes PICO_DEFAULT_LED_PIN.
     */
    LedControl();

    /**
     * @brief Checks elapsed time and toggles the LED if the interval has elapsed.
     *        Safe to call frequently in main loop or Core 1 task.
     */
    void update();

    /**
     * @brief Configures blink interval period in milliseconds (thread-safe).
     * @param speed_ms Blink interval duration in milliseconds (e.g. LED_BLINK_SLOW, LED_BLINK_FAST).
     */
    void set_blink_speed(uint32_t speed_ms);
};