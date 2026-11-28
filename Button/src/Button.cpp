#include "Button.h"

Button *Button::s_instances[NUM_BANK0_GPIOS] = {nullptr};

Button::Button(uint pin,
               bool active_low,
               bool enable_pull,
               uint32_t debounce_ms,
               uint32_t double_click_ms,
               uint32_t long_press_ms)
    : m_pin(pin),
      m_active_low(active_low),
      m_enable_pull(enable_pull),
      m_initialized(false),
      m_debounce_us(debounce_ms * 1000),
      m_double_click_us(double_click_ms * 1000),
      m_long_press_us(long_press_ms * 1000),
      m_state(State::IDLE),
      m_stable_pressed(false),
      m_debouncing(false),
      m_last_edge_us(0),
      m_state_start_us(0),
      m_alarm_id(0),
      m_canceled_alarm_id(0),
      m_head(0),
      m_tail(0),
      m_count(0)
{
    critical_section_init(&m_crit_sec);
    for (size_t i = 0; i < EVENT_QUEUE_SIZE; ++i)
    {
        m_queue[i] = Event::NONE;
    }
    init();
}

Button::~Button()
{
    if (m_pin < NUM_BANK0_GPIOS)
    {
        gpio_set_irq_enabled(m_pin, GPIO_IRQ_EDGE_FALL | GPIO_IRQ_EDGE_RISE, false);
        if (s_instances[m_pin] == this)
        {
            s_instances[m_pin] = nullptr;
        }
    }

    alarm_id_t active_alarm = 0;
    critical_section_enter_blocking(&m_crit_sec);
    active_alarm = m_alarm_id;
    m_canceled_alarm_id = active_alarm;
    m_alarm_id = 0;
    m_debouncing = false;
    critical_section_exit(&m_crit_sec);

    if (active_alarm > 0)
    {
        cancel_alarm(active_alarm);
    }

    critical_section_deinit(&m_crit_sec);
}

void Button::init()
{
    if (m_pin >= NUM_BANK0_GPIOS)
    {
        return;
    }

    // Cancel any active alarm if re-initializing
    alarm_id_t active_alarm = 0;
    critical_section_enter_blocking(&m_crit_sec);
    active_alarm = m_alarm_id;
    m_canceled_alarm_id = active_alarm;
    m_alarm_id = 0;
    m_debouncing = false;
    critical_section_exit(&m_crit_sec);

    if (active_alarm > 0)
    {
        cancel_alarm(active_alarm);
    }

    gpio_init(m_pin);
    gpio_set_dir(m_pin, GPIO_IN);

    if (m_enable_pull)
    {
        if (m_active_low)
        {
            gpio_pull_up(m_pin);
        }
        else
        {
            gpio_pull_down(m_pin);
        }
    }
    else
    {
        gpio_disable_pulls(m_pin);
    }

    gpio_set_input_hysteresis_enabled(m_pin, true);

    critical_section_enter_blocking(&m_crit_sec);
    m_stable_pressed = read_raw_pressed();
    m_state = m_stable_pressed ? State::WAIT_RELEASE : State::IDLE;
    s_instances[m_pin] = this;
    m_initialized = true;
    critical_section_exit(&m_crit_sec);

    gpio_set_irq_enabled_with_callback(
        m_pin,
        GPIO_IRQ_EDGE_FALL | GPIO_IRQ_EDGE_RISE,
        true,
        &Button::gpio_irq_callback);
}

bool Button::read_raw_pressed() const
{
    bool raw_high = gpio_get(m_pin);
    return m_active_low ? !raw_high : raw_high;
}

void Button::push_event_locked(Event ev)
{
    if (ev == Event::NONE)
    {
        return;
    }

    if (m_count >= EVENT_QUEUE_SIZE)
    {
        // Drop oldest event on overflow so newest gesture is preserved
        m_tail = (m_tail + 1) % EVENT_QUEUE_SIZE;
        m_count--;
    }

    m_queue[m_head] = ev;
    m_head = (m_head + 1) % EVENT_QUEUE_SIZE;
    m_count++;
}

void Button::gpio_irq_callback(uint gpio, uint32_t events)
{
    (void)events;
    if (gpio < NUM_BANK0_GPIOS)
    {
        Button *instance = s_instances[gpio];
        if (instance != nullptr)
        {
            instance->handle_gpio_irq();
        }
    }
}

int64_t Button::alarm_callback(alarm_id_t id, void *user_data)
{
    Button *instance = static_cast<Button *>(user_data);
    if (instance == nullptr)
    {
        return 0;
    }
    return instance->handle_alarm(id);
}

void Button::handle_gpio_irq()
{
    uint64_t now_us = time_us_64();
    alarm_id_t alarm_to_cancel = 0;
    bool schedule_debounce = false;

    critical_section_enter_blocking(&m_crit_sec);
    m_last_edge_us = now_us;
    if (!m_debouncing)
    {
        m_debouncing = true;
        schedule_debounce = true;
        alarm_to_cancel = m_alarm_id;
        m_canceled_alarm_id = alarm_to_cancel;
        m_alarm_id = 0;
    }
    critical_section_exit(&m_crit_sec);

    if (alarm_to_cancel > 0)
    {
        cancel_alarm(alarm_to_cancel);
    }

    if (schedule_debounce)
    {
        uint32_t delay_us = m_debounce_us > 0 ? m_debounce_us : 1000;
        alarm_id_t new_id = add_alarm_in_us(delay_us, &Button::alarm_callback, this, true);
        if (new_id > 0)
        {
            critical_section_enter_blocking(&m_crit_sec);
            if (m_debouncing && m_alarm_id == 0)
            {
                m_alarm_id = new_id;
            }
            critical_section_exit(&m_crit_sec);
        }
    }
}

int64_t Button::handle_alarm(alarm_id_t id)
{
    uint64_t now_us = time_us_64();
    int64_t next_delay_us = 0;

    critical_section_enter_blocking(&m_crit_sec);

    if (id == m_canceled_alarm_id)
    {
        critical_section_exit(&m_crit_sec);
        return 0;
    }

    m_alarm_id = id;

    if (m_debouncing)
    {
        uint64_t elapsed_us = now_us - m_last_edge_us;
        if (elapsed_us < m_debounce_us)
        {
            next_delay_us = static_cast<int64_t>(m_debounce_us - elapsed_us);
            critical_section_exit(&m_crit_sec);
            return next_delay_us;
        }

        // Pin has been stable for at least m_debounce_us
        m_debouncing = false;
        bool pressed = read_raw_pressed();

        if (pressed != m_stable_pressed)
        {
            m_stable_pressed = pressed;

            if (pressed)
            {
                // Clean transition: RELEASED -> PRESSED
                if (m_state == State::WAIT_DOUBLE_CLICK)
                {
                    push_event_locked(Event::DOUBLE_CLICK);
                    m_state = State::WAIT_RELEASE;
                    m_alarm_id = 0;
                    critical_section_exit(&m_crit_sec);
                    return 0;
                }
                else
                {
                    m_state = State::FIRST_PRESS;
                    m_state_start_us = m_last_edge_us;
                }
            }
            else
            {
                // Clean transition: PRESSED -> RELEASED
                if (m_state == State::FIRST_PRESS)
                {
                    if (m_double_click_us == 0)
                    {
                        push_event_locked(Event::CLICK);
                        m_state = State::IDLE;
                        m_alarm_id = 0;
                        critical_section_exit(&m_crit_sec);
                        return 0;
                    }
                    m_state = State::WAIT_DOUBLE_CLICK;
                    m_state_start_us = m_last_edge_us;
                }
                else
                {
                    m_state = State::IDLE;
                    m_alarm_id = 0;
                    critical_section_exit(&m_crit_sec);
                    return 0;
                }
            }
        }
    }

    // Evaluate state timeouts (either directly when timer expires, or after debounce settles)
    if (m_state == State::FIRST_PRESS)
    {
        int64_t remaining_us = static_cast<int64_t>(m_state_start_us + m_long_press_us) - static_cast<int64_t>(now_us);
        if (remaining_us <= 0)
        {
            push_event_locked(Event::LONG_PRESS);
            m_state = State::WAIT_RELEASE;
            m_alarm_id = 0;
            next_delay_us = 0;
        }
        else
        {
            next_delay_us = remaining_us;
        }
    }
    else if (m_state == State::WAIT_DOUBLE_CLICK)
    {
        int64_t remaining_us = static_cast<int64_t>(m_state_start_us + m_double_click_us) - static_cast<int64_t>(now_us);
        if (remaining_us <= 0)
        {
            push_event_locked(Event::CLICK);
            m_state = State::IDLE;
            m_alarm_id = 0;
            next_delay_us = 0;
        }
        else
        {
            next_delay_us = remaining_us;
        }
    }
    else
    {
        m_alarm_id = 0;
        next_delay_us = 0;
    }

    critical_section_exit(&m_crit_sec);
    return next_delay_us;
}

Button::Event Button::get_event()
{
    Event ev = Event::NONE;
    critical_section_enter_blocking(&m_crit_sec);
    if (m_count > 0)
    {
        ev = m_queue[m_tail];
        m_queue[m_tail] = Event::NONE;
        m_tail = (m_tail + 1) % EVENT_QUEUE_SIZE;
        m_count--;
    }
    critical_section_exit(&m_crit_sec);
    return ev;
}

Button::Event Button::peek_event() const
{
    Event ev = Event::NONE;
    critical_section_enter_blocking(&m_crit_sec);
    if (m_count > 0)
    {
        ev = m_queue[m_tail];
    }
    critical_section_exit(&m_crit_sec);
    return ev;
}

bool Button::has_event() const
{
    bool has = false;
    critical_section_enter_blocking(&m_crit_sec);
    has = (m_count > 0);
    critical_section_exit(&m_crit_sec);
    return has;
}

void Button::clear_events()
{
    critical_section_enter_blocking(&m_crit_sec);
    m_head = 0;
    m_tail = 0;
    m_count = 0;
    for (size_t i = 0; i < EVENT_QUEUE_SIZE; ++i)
    {
        m_queue[i] = Event::NONE;
    }
    critical_section_exit(&m_crit_sec);
}

bool Button::is_pressed() const
{
    bool pressed = false;
    critical_section_enter_blocking(&m_crit_sec);
    pressed = m_stable_pressed;
    critical_section_exit(&m_crit_sec);
    return pressed;
}

bool Button::read_raw() const
{
    return read_raw_pressed();
}

void Button::set_debounce_time(uint32_t debounce_ms)
{
    critical_section_enter_blocking(&m_crit_sec);
    m_debounce_us = debounce_ms * 1000;
    critical_section_exit(&m_crit_sec);
}

void Button::set_double_click_time(uint32_t double_click_ms)
{
    critical_section_enter_blocking(&m_crit_sec);
    m_double_click_us = double_click_ms * 1000;
    critical_section_exit(&m_crit_sec);
}

void Button::set_long_press_time(uint32_t long_press_ms)
{
    critical_section_enter_blocking(&m_crit_sec);
    m_long_press_us = long_press_ms * 1000;
    critical_section_exit(&m_crit_sec);
}

const char *Button::event_to_string(Event event)
{
    switch (event)
    {
    case Event::NONE:
        return "NONE";
    case Event::CLICK:
        return "CLICK";
    case Event::DOUBLE_CLICK:
        return "DOUBLE_CLICK";
    case Event::LONG_PRESS:
        return "LONG_PRESS";
    default:
        return "UNKNOWN";
    }
}
