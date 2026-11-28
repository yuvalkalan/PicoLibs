#pragma once

#include <cstdint>
#include <cstddef>
#include "pico/stdlib.h"
#include "pico/critical_section.h"
#include "pico/time.h"
#include "hardware/gpio.h"

/**
 * @brief Interrupt-driven non-blocking GPIO button driver with hardware debouncing
 *        and multi-action detection (Click, Double Click, and Long Press).
 *
 * Uses RP2040/RP2350 GPIO edge interrupts and Pico SDK hardware alarms in the background
 * to debounce mechanical switch contacts and classify press gestures into a thread-safe,
 * multicore-safe FIFO event mailbox.
 */
class Button
{
public:
    /**
     * @brief Detected button press event types.
     */
    enum class Event : uint8_t
    {
        NONE = 0,     ///< No event pending in the queue
        CLICK,        ///< Single short press and release
        DOUBLE_CLICK, ///< Two rapid presses within the double-click time window
        LONG_PRESS    ///< Button held continuously for over the long-press threshold (default 1000 ms)
    };

    static constexpr uint32_t DEFAULT_DEBOUNCE_MS = 25;       ///< Default contact debounce time in milliseconds
    static constexpr uint32_t DEFAULT_DOUBLE_CLICK_MS = 300;  ///< Default maximum gap between clicks for a double-click (ms)
    static constexpr uint32_t DEFAULT_LONG_PRESS_MS = 1000;   ///< Default hold duration for a long press (1 second)
    static constexpr size_t EVENT_QUEUE_SIZE = 16;            ///< Maximum number of buffered events in the mailbox queue

private:
    enum class State : uint8_t
    {
        IDLE = 0,
        FIRST_PRESS,
        WAIT_DOUBLE_CLICK,
        WAIT_RELEASE
    };

    uint m_pin;
    bool m_active_low;
    bool m_enable_pull;
    bool m_initialized;

    uint32_t m_debounce_us;
    uint32_t m_double_click_us;
    uint32_t m_long_press_us;

    mutable critical_section_t m_crit_sec;

    // Background ISR state machine fields
    State m_state;
    bool m_stable_pressed;
    bool m_debouncing;
    uint64_t m_last_edge_us;
    uint64_t m_state_start_us;
    alarm_id_t m_alarm_id;
    alarm_id_t m_canceled_alarm_id;

    // Thread-safe FIFO event ring buffer
    Event m_queue[EVENT_QUEUE_SIZE];
    uint8_t m_head;
    uint8_t m_tail;
    uint8_t m_count;

    // Static per-GPIO instance registry for routing shared GPIO IRQ callbacks
    static Button *s_instances[NUM_BANK0_GPIOS];

    /** @brief Shared Pico SDK GPIO interrupt callback router. */
    static void gpio_irq_callback(uint gpio, uint32_t events);

    /** @brief Pico SDK alarm callback router. */
    static int64_t alarm_callback(alarm_id_t id, void *user_data);

    /** @brief Handles a GPIO edge interrupt for this button instance. */
    void handle_gpio_irq();

    /** @brief Handles debounce and gesture timeout alarms for this button instance. */
    int64_t handle_alarm(alarm_id_t id);

    /** @brief Enqueues a detected event into the internal ring buffer (must be called inside critical section). */
    void push_event_locked(Event ev);

    /** @brief Reads the instantaneous logical pressed state from the GPIO pin. */
    bool read_raw_pressed() const;

public:
    /**
     * @brief Constructs and initializes an interrupt-driven Button instance.
     *
     * @param pin GPIO pin number connected to the button (e.g. ADS1115_M::LEFT_BUTTON).
     * @param active_low true if pressing the button pulls the pin to GND (default true).
     * @param enable_pull true to enable internal pull-up (if active_low) or pull-down (if active_high) resistor.
     * @param debounce_ms Contact bounce settling time in milliseconds (default 25 ms).
     * @param double_click_ms Maximum interval in milliseconds between first release and second press for a double-click (default 300 ms).
     * @param long_press_ms Minimum hold time in milliseconds to trigger a long press (default 1000 ms).
     */
    explicit Button(uint pin,
                    bool active_low = true,
                    bool enable_pull = true,
                    uint32_t debounce_ms = DEFAULT_DEBOUNCE_MS,
                    uint32_t double_click_ms = DEFAULT_DOUBLE_CLICK_MS,
                    uint32_t long_press_ms = DEFAULT_LONG_PRESS_MS);

    /**
     * @brief Destructs the Button instance, disabling its GPIO IRQ and canceling any pending alarm.
     */
    ~Button();

    // Non-copyable to preserve instance registry and critical section integrity
    Button(const Button &) = delete;
    Button &operator=(const Button &) = delete;

    /**
     * @brief Initializes (or re-initializes) the GPIO pin, pull resistors, and edge interrupts on the calling core.
     *        Automatically called by the constructor.
     */
    void init();

    /**
     * @brief Non-blocking retrieval of the next detected button event from the mailbox queue.
     * @return The oldest queued Button::Event (CLICK, DOUBLE_CLICK, LONG_PRESS), or Event::NONE if empty.
     */
    Event get_event();

    /**
     * @brief Peeks at the oldest pending event in the mailbox queue without removing it.
     * @return The oldest queued Button::Event, or Event::NONE if empty.
     */
    Event peek_event() const;

    /**
     * @brief Checks whether one or more button events are waiting in the mailbox queue.
     * @return true if at least one event is available, false otherwise.
     */
    bool has_event() const;

    /**
     * @brief Clears all pending events from the mailbox queue.
     */
    void clear_events();

    /**
     * @brief Returns the current debounced logical state of the button.
     * @return true if the button is currently pressed, false if released.
     */
    bool is_pressed() const;

    /**
     * @brief Reads the un-debounced instantaneous logical state directly from the GPIO hardware pin.
     * @return true if the pin is currently at its active level, false otherwise.
     */
    bool read_raw() const;

    /**
     * @brief Returns the GPIO pin number assigned to this button.
     */
    uint get_pin() const { return m_pin; }

    /**
     * @brief Updates the contact debounce duration in milliseconds.
     * @param debounce_ms Debounce window in milliseconds.
     */
    void set_debounce_time(uint32_t debounce_ms);

    /**
     * @brief Updates the double-click detection window in milliseconds.
     * @param double_click_ms Maximum interval between clicks in milliseconds (0 disables double-click detection).
     */
    void set_double_click_time(uint32_t double_click_ms);

    /**
     * @brief Updates the long-press hold threshold in milliseconds.
     * @param long_press_ms Hold duration required for a long press in milliseconds (default 1000 ms).
     */
    void set_long_press_time(uint32_t long_press_ms);

    /**
     * @brief Converts a Button::Event enum value to a human-readable C-string.
     * @param event Event value to convert.
     * @return Constant string ("NONE", "CLICK", "DOUBLE_CLICK", or "LONG_PRESS").
     */
    static const char *event_to_string(Event event);
};
