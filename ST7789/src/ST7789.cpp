#include "ST7789.h"
#include "ST7789_Font.h"
#include "hardware/clocks.h"

ST7789 *ST7789::s_dma_instances[NUM_DMA_CHANNELS] = {nullptr};

void ST7789::dma_irq_handler()
{
    for (uint i = 0; i < NUM_DMA_CHANNELS; i++)
    {
        if (s_dma_instances[i] && dma_channel_get_irq0_status(i))
        {
            s_dma_instances[i]->handle_dma_irq();
        }
    }
}

void ST7789::handle_dma_irq()
{
    dma_channel_acknowledge_irq0(m_dma_chan);

    if (m_dma_cur_line + 1 < m_dma_total_lines)
    {
        m_dma_cur_line++;
        const uint8_t *src = (const uint8_t *)&m_buffer[(size_t)(m_tx_y_min + m_dma_cur_line) * m_width + m_tx_x_min];
        uint32_t count = (uint32_t)(m_tx_x_max - m_tx_x_min + 1) * sizeof(uint16_t);
        dma_channel_transfer_from_buffer_now(m_dma_chan, src, count);
    }
    else
    {
        // All lines transferred to SPI TX FIFO; wait for SPI FIFO to shift out bits
        while (spi_is_busy(m_spi))
        {
            tight_loop_contents();
        }
        deselect();
        m_busy = false;
    }
}

// Constructor 1: Default configuration without CS or MISO
ST7789::ST7789(spi_inst_t *spi, uint sck, uint mosi, uint dc, uint rst, uint bl,
               uint16_t width, uint16_t height, uint baudrate, int dma_chan,
               uint16_t *external_buffer)
    : HighSPI(spi, sck, mosi, baudrate),
      m_dc(dc), m_rst(rst), m_bl(bl),
      m_width(width), m_height(height),
      m_col_offset(0), m_row_offset(0), m_rotation(0),
      m_dma_chan(dma_chan), m_dma_claimed(false), m_busy(false),
      m_buffer(external_buffer), m_buffer_allocated(false),
      m_dirty(true),
      m_dirty_x_min(0), m_dirty_y_min(0),
      m_dirty_x_max(width > 0 ? width - 1 : 0),
      m_dirty_y_max(height > 0 ? height - 1 : 0),
      m_tx_x_min(0), m_tx_y_min(0), m_tx_x_max(0), m_tx_y_max(0),
      m_dma_cur_line(0), m_dma_total_lines(0)
{
    if (!m_buffer)
    {
        m_buffer = new uint16_t[(size_t)m_width * m_height];
        m_buffer_allocated = true;
    }
    memset(m_buffer, 0, (size_t)m_width * m_height * sizeof(uint16_t));
}

// Constructor 2: Config struct
ST7789::ST7789(const Config &c)
    : HighSPI(c.spi, c.miso, c.cs, c.sck, c.mosi, c.baudrate),
      m_dc(c.dc), m_rst(c.rst), m_bl(c.bl),
      m_width(c.width), m_height(c.height),
      m_col_offset(0), m_row_offset(0), m_rotation(0),
      m_dma_chan(c.dma_chan), m_dma_claimed(false), m_busy(false),
      m_buffer(c.external_buffer), m_buffer_allocated(false),
      m_dirty(true),
      m_dirty_x_min(0), m_dirty_y_min(0),
      m_dirty_x_max(c.width > 0 ? c.width - 1 : 0),
      m_dirty_y_max(c.height > 0 ? c.height - 1 : 0),
      m_tx_x_min(0), m_tx_y_min(0), m_tx_x_max(0), m_tx_y_max(0),
      m_dma_cur_line(0), m_dma_total_lines(0)
{
    if (!m_buffer)
    {
        m_buffer = new uint16_t[(size_t)m_width * m_height];
        m_buffer_allocated = true;
    }
    memset(m_buffer, 0, (size_t)m_width * m_height * sizeof(uint16_t));
}

ST7789::~ST7789()
{
    wait_for_update();

    if (m_dma_chan >= 0)
    {
        dma_channel_set_irq0_enabled(m_dma_chan, false);
        s_dma_instances[m_dma_chan] = nullptr;

        bool any_remaining = false;
        for (uint i = 0; i < NUM_DMA_CHANNELS; i++)
        {
            if (s_dma_instances[i] != nullptr)
            {
                any_remaining = true;
                break;
            }
        }
        if (!any_remaining)
        {
            irq_remove_handler(DMA_IRQ_0, dma_irq_handler);
        }

        if (m_dma_claimed)
        {
            dma_channel_unclaim(m_dma_chan);
        }
    }

    if (m_buffer_allocated && m_buffer)
    {
        delete[] m_buffer;
        m_buffer = nullptr;
    }
}

void ST7789::write_command(uint8_t cmd)
{
    gpio_put(m_dc, 0); // DC = 0 for command
    select();
    spi_write_blocking(m_spi, &cmd, 1);
    deselect();
}

void ST7789::write_data(const uint8_t *data, size_t length)
{
    gpio_put(m_dc, 1); // DC = 1 for data
    select();
    spi_write_blocking(m_spi, data, length);
    deselect();
}

void ST7789::write_data_byte(uint8_t data)
{
    gpio_put(m_dc, 1);
    select();
    spi_write_blocking(m_spi, &data, 1);
    deselect();
}

void ST7789::reset()
{
    if (m_rst != PIN_UNUSED)
    {
        gpio_put(m_rst, 1);
        sleep_ms(10);
        gpio_put(m_rst, 0);
        sleep_ms(20);
        gpio_put(m_rst, 1);
        sleep_ms(120);
    }
    else
    {
        write_command(ST7789_SWRESET);
        sleep_ms(150);
    }
}

void ST7789::init()
{
    // 1. Initialize SPI peripheral via HighSPI
    init_spi();
    spi_set_format(m_spi, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);

    // 2. Initialize DC pin
    gpio_init(m_dc);
    gpio_set_dir(m_dc, GPIO_OUT);
    gpio_put(m_dc, 1);

    // 3. Initialize Reset pin if present
    if (m_rst != PIN_UNUSED)
    {
        gpio_init(m_rst);
        gpio_set_dir(m_rst, GPIO_OUT);
        gpio_put(m_rst, 1);
    }

    // 4. Initialize Backlight pin if present
    if (m_bl != PIN_UNUSED)
    {
        gpio_init(m_bl);
        gpio_set_dir(m_bl, GPIO_OUT);
        gpio_put(m_bl, 1); // Turn backlight on
    }

    // 5. Hardware reset
    reset();

    // 6. Claim DMA channel
    if (m_dma_chan < 0)
    {
        m_dma_chan = dma_claim_unused_channel(true);
        m_dma_claimed = true;
    }

    // 7. Configure DMA channel for 8-bit SPI transfers
    dma_channel_config c = dma_channel_get_default_config(m_dma_chan);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_8);
    channel_config_set_read_increment(&c, true);
    channel_config_set_write_increment(&c, false);
    channel_config_set_dreq(&c, spi_get_dreq(m_spi, true));

    dma_channel_configure(
        m_dma_chan,
        &c,
        &spi_get_hw(m_spi)->dr, // write address
        nullptr,                // read address (set later per transfer)
        0,                      // transfer count (set later per transfer)
        false                   // start immediately = false
    );

    // 8. Register DMA interrupt handler
    s_dma_instances[m_dma_chan] = this;
    dma_channel_set_irq0_enabled(m_dma_chan, true);
    irq_add_shared_handler(DMA_IRQ_0, dma_irq_handler, PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
    irq_set_enabled(DMA_IRQ_0, true);

    // 9. Display initialization sequence
    write_command(ST7789_SWRESET);
    sleep_ms(150);

    write_command(ST7789_SLPOUT);
    sleep_ms(120);

    write_command(ST7789_COLMOD);
    write_data_byte(0x55); // 16-bit color format (RGB565)
    sleep_ms(10);

    set_rotation(0);

    write_command(ST7789_INVON); // Display inversion on (standard for ST7789 IPS panels)
    sleep_ms(10);

    write_command(ST7789_NORON); // Normal display mode on
    sleep_ms(10);

    write_command(ST7789_DISPON); // Main screen turned on
    sleep_ms(120);

    // 10. Initial clear
    clear(ST7789Colors::BLACK);
}

void ST7789::set_rotation(uint8_t rotation)
{
    m_rotation = rotation % 4;
    uint8_t madctl = 0;

    switch (m_rotation)
    {
    case 0: // 0 deg (Portrait)
        madctl = ST7789_MADCTL_RGB;
        m_col_offset = 0;
        m_row_offset = 0;
        break;
    case 1: // 90 deg (Landscape)
        madctl = ST7789_MADCTL_MX | ST7789_MADCTL_MV | ST7789_MADCTL_RGB;
        m_col_offset = 0;
        m_row_offset = 0;
        break;
    case 2: // 180 deg (Inverted Portrait)
        madctl = ST7789_MADCTL_MX | ST7789_MADCTL_MY | ST7789_MADCTL_RGB;
        m_col_offset = 0;
        m_row_offset = (m_height == 240 && m_width == 240) ? 80 : 0;
        break;
    case 3: // 270 deg (Inverted Landscape)
        madctl = ST7789_MADCTL_MY | ST7789_MADCTL_MV | ST7789_MADCTL_RGB;
        m_col_offset = (m_height == 240 && m_width == 240) ? 80 : 0;
        m_row_offset = 0;
        break;
    }

    write_command(ST7789_MADCTL);
    write_data_byte(madctl);
}

void ST7789::set_offset(uint16_t col_offset, uint16_t row_offset)
{
    m_col_offset = col_offset;
    m_row_offset = row_offset;
}

void ST7789::set_inversion(bool invert)
{
    write_command(invert ? ST7789_INVON : ST7789_INVOFF);
}

void ST7789::set_backlight(bool on)
{
    if (m_bl != PIN_UNUSED)
    {
        gpio_put(m_bl, on ? 1 : 0);
    }
}

void ST7789::sleep(bool enable)
{
    write_command(enable ? ST7789_SLPIN : ST7789_SLPOUT);
    sleep_ms(120);
}

void ST7789::set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    uint16_t xs = x0 + m_col_offset;
    uint16_t xe = x1 + m_col_offset;
    uint16_t ys = y0 + m_row_offset;
    uint16_t ye = y1 + m_row_offset;

    uint8_t col_data[4] = {
        (uint8_t)(xs >> 8), (uint8_t)(xs & 0xFF),
        (uint8_t)(xe >> 8), (uint8_t)(xe & 0xFF)};
    write_command(ST7789_CASET);
    write_data(col_data, 4);

    uint8_t row_data[4] = {
        (uint8_t)(ys >> 8), (uint8_t)(ys & 0xFF),
        (uint8_t)(ye >> 8), (uint8_t)(ye & 0xFF)};
    write_command(ST7789_RASET);
    write_data(row_data, 4);
}

void ST7789::mark_dirty(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    if (x0 < 0)
        x0 = 0;
    if (y0 < 0)
        y0 = 0;
    if (x1 >= m_width)
        x1 = m_width - 1;
    if (y1 >= m_height)
        y1 = m_height - 1;
    if (x0 > x1 || y0 > y1)
        return;

    if (!m_dirty)
    {
        m_dirty_x_min = x0;
        m_dirty_x_max = x1;
        m_dirty_y_min = y0;
        m_dirty_y_max = y1;
        m_dirty = true;
    }
    else
    {
        if (x0 < m_dirty_x_min)
            m_dirty_x_min = x0;
        if (x1 > m_dirty_x_max)
            m_dirty_x_max = x1;
        if (y0 < m_dirty_y_min)
            m_dirty_y_min = y0;
        if (y1 > m_dirty_y_max)
            m_dirty_y_max = y1;
    }
}

void ST7789::invalidate()
{
    mark_dirty(0, 0, m_width - 1, m_height - 1);
}

void ST7789::invalidate_rect(int16_t x, int16_t y, int16_t w, int16_t h)
{
    if (w <= 0 || h <= 0)
        return;
    mark_dirty(x, y, x + w - 1, y + h - 1);
}

bool ST7789::is_busy()
{
    if (!m_busy)
    {
        return false;
    }

    uint32_t ints = save_and_disable_interrupts();
    if (!m_busy)
    {
        restore_interrupts(ints);
        return false;
    }

    if (dma_channel_is_busy(m_dma_chan))
    {
        restore_interrupts(ints);
        return true;
    }

    // Advance to next row if not triggered by IRQ yet (e.g. if interrupts were masked)
    if (m_dma_cur_line + 1 < m_dma_total_lines)
    {
        m_dma_cur_line++;
        const uint8_t *src = (const uint8_t *)&m_buffer[(size_t)(m_tx_y_min + m_dma_cur_line) * m_width + m_tx_x_min];
        uint32_t count = (uint32_t)(m_tx_x_max - m_tx_x_min + 1) * sizeof(uint16_t);
        dma_channel_acknowledge_irq0(m_dma_chan);
        dma_channel_transfer_from_buffer_now(m_dma_chan, src, count);
        restore_interrupts(ints);
        return true;
    }

    if (spi_is_busy(m_spi))
    {
        restore_interrupts(ints);
        return true;
    }

    deselect();
    m_busy = false;
    restore_interrupts(ints);
    return false;
}

void ST7789::wait_for_update()
{
    while (is_busy())
    {
        tight_loop_contents();
    }
}

void ST7789::update()
{
    // Requirement: If an update is called while a previous update is still in progress,
    // the call should be ignored.
    if (is_busy())
    {
        return;
    }

    // Nothing changed in buffer
    if (!m_dirty)
    {
        return;
    }

    // Requirement: Perform updates only for rectangular areas whose content has changed.
    m_tx_x_min = m_dirty_x_min;
    m_tx_x_max = m_dirty_x_max;
    m_tx_y_min = m_dirty_y_min;
    m_tx_y_max = m_dirty_y_max;

    // Reset dirty bounding box for subsequent buffer modifications
    m_dirty = false;
    m_dirty_x_min = m_width > 0 ? m_width - 1 : 0;
    m_dirty_y_min = m_height > 0 ? m_height - 1 : 0;
    m_dirty_x_max = 0;
    m_dirty_y_max = 0;

    uint16_t w = m_tx_x_max - m_tx_x_min + 1;
    uint16_t h = m_tx_y_max - m_tx_y_min + 1;

    set_window(m_tx_x_min, m_tx_y_min, m_tx_x_max, m_tx_y_max);

    write_command(ST7789_RAMWR);

    gpio_put(m_dc, 1); // Data mode
    select();

    m_busy = true;

    if (w == m_width)
    {
        // Contiguous block optimization: all h rows are completely contiguous in memory
        m_dma_total_lines = 1;
        m_dma_cur_line = 0;
        const uint8_t *src = (const uint8_t *)&m_buffer[(size_t)m_tx_y_min * m_width];
        uint32_t count = (uint32_t)h * m_width * sizeof(uint16_t);
        dma_channel_transfer_from_buffer_now(m_dma_chan, src, count);
    }
    else
    {
        // Non-contiguous sub-rectangle: transmit row-by-row
        m_dma_total_lines = h;
        m_dma_cur_line = 0;
        const uint8_t *src = (const uint8_t *)&m_buffer[(size_t)m_tx_y_min * m_width + m_tx_x_min];
        uint32_t count = (uint32_t)w * sizeof(uint16_t);
        dma_channel_transfer_from_buffer_now(m_dma_chan, src, count);
    }
}

// ========================================================
// Graphics Primitives
// ========================================================

void ST7789::clear(uint16_t color)
{
    uint16_t swapped = (color >> 8) | (color << 8);
    size_t total = (size_t)m_width * m_height;
    for (size_t i = 0; i < total; ++i)
    {
        m_buffer[i] = swapped;
    }
    mark_dirty(0, 0, m_width - 1, m_height - 1);
}

void ST7789::draw_pixel(int16_t x, int16_t y, uint16_t color)
{
    if (x < 0 || x >= m_width || y < 0 || y >= m_height)
    {
        return;
    }
    // Store in big-endian byte order for SPI
    m_buffer[(size_t)y * m_width + x] = (color >> 8) | (color << 8);
    mark_dirty(x, y, x, y);
}

uint16_t ST7789::get_pixel(int16_t x, int16_t y) const
{
    if (x < 0 || x >= m_width || y < 0 || y >= m_height)
    {
        return 0;
    }
    uint16_t raw = m_buffer[(size_t)y * m_width + x];
    return (raw >> 8) | (raw << 8);
}

void ST7789::draw_fast_h_line(int16_t x, int16_t y, int16_t w, uint16_t color)
{
    if (y < 0 || y >= m_height || w <= 0)
        return;
    int16_t x0 = x;
    int16_t x1 = x + w - 1;
    if (x0 < 0)
        x0 = 0;
    if (x1 >= m_width)
        x1 = m_width - 1;
    if (x0 > x1)
        return;

    uint16_t swapped = (color >> 8) | (color << 8);
    uint16_t *row = &m_buffer[(size_t)y * m_width + x0];
    int16_t count = x1 - x0 + 1;
    for (int16_t i = 0; i < count; ++i)
    {
        row[i] = swapped;
    }
    mark_dirty(x0, y, x1, y);
}

void ST7789::draw_fast_v_line(int16_t x, int16_t y, int16_t h, uint16_t color)
{
    if (x < 0 || x >= m_width || h <= 0)
        return;
    int16_t y0 = y;
    int16_t y1 = y + h - 1;
    if (y0 < 0)
        y0 = 0;
    if (y1 >= m_height)
        y1 = m_height - 1;
    if (y0 > y1)
        return;

    uint16_t swapped = (color >> 8) | (color << 8);
    for (int16_t r = y0; r <= y1; ++r)
    {
        m_buffer[(size_t)r * m_width + x] = swapped;
    }
    mark_dirty(x, y0, x, y1);
}

void ST7789::draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color)
{
    if (x0 == x1)
    {
        draw_fast_v_line(x0, y0 <= y1 ? y0 : y1, (y0 <= y1 ? y1 - y0 : y0 - y1) + 1, color);
        return;
    }
    if (y0 == y1)
    {
        draw_fast_h_line(x0 <= x1 ? x0 : x1, y0, (x0 <= x1 ? x1 - x0 : x0 - x1) + 1, color);
        return;
    }

    int16_t dx = (x1 >= x0) ? (x1 - x0) : (x0 - x1);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t dy = (y1 >= y0) ? (y0 - y1) : (y1 - y0); // dy is negative
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx + dy;

    while (true)
    {
        draw_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1)
            break;
        int16_t e2 = err << 1;
        if (e2 >= dy)
        {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}

void ST7789::draw_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color)
{
    if (w <= 0 || h <= 0)
        return;
    draw_fast_h_line(x, y, w, color);
    draw_fast_h_line(x, y + h - 1, w, color);
    draw_fast_v_line(x, y, h, color);
    draw_fast_v_line(x + w - 1, y, h, color);
}

void ST7789::fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color)
{
    if (w <= 0 || h <= 0)
        return;
    int16_t x0 = x;
    int16_t y0 = y;
    int16_t x1 = x + w - 1;
    int16_t y1 = y + h - 1;

    if (x0 < 0)
        x0 = 0;
    if (y0 < 0)
        y0 = 0;
    if (x1 >= m_width)
        x1 = m_width - 1;
    if (y1 >= m_height)
        y1 = m_height - 1;
    if (x0 > x1 || y0 > y1)
        return;

    uint16_t swapped = (color >> 8) | (color << 8);
    int16_t line_len = x1 - x0 + 1;
    for (int16_t r = y0; r <= y1; ++r)
    {
        uint16_t *row = &m_buffer[(size_t)r * m_width + x0];
        for (int16_t c = 0; c < line_len; ++c)
        {
            row[c] = swapped;
        }
    }
    mark_dirty(x0, y0, x1, y1);
}

void ST7789::draw_circle(int16_t x0, int16_t y0, int16_t r, uint16_t color)
{
    int16_t f = 1 - r;
    int16_t ddF_x = 1;
    int16_t ddF_y = -2 * r;
    int16_t x = 0;
    int16_t y = r;

    draw_pixel(x0, y0 + r, color);
    draw_pixel(x0, y0 - r, color);
    draw_pixel(x0 + r, y0, color);
    draw_pixel(x0 - r, y0, color);

    while (x < y)
    {
        if (f >= 0)
        {
            y--;
            ddF_y += 2;
            f += ddF_y;
        }
        x++;
        ddF_x += 2;
        f += ddF_x;

        draw_pixel(x0 + x, y0 + y, color);
        draw_pixel(x0 - x, y0 + y, color);
        draw_pixel(x0 + x, y0 - y, color);
        draw_pixel(x0 - x, y0 - y, color);
        draw_pixel(x0 + y, y0 + x, color);
        draw_pixel(x0 - y, y0 + x, color);
        draw_pixel(x0 + y, y0 - x, color);
        draw_pixel(x0 - y, y0 - x, color);
    }
}

void ST7789::fill_circle(int16_t x0, int16_t y0, int16_t r, uint16_t color)
{
    draw_fast_v_line(x0, y0 - r, 2 * r + 1, color);
    int16_t f = 1 - r;
    int16_t ddF_x = 1;
    int16_t ddF_y = -2 * r;
    int16_t x = 0;
    int16_t y = r;

    while (x < y)
    {
        if (f >= 0)
        {
            y--;
            ddF_y += 2;
            f += ddF_y;
        }
        x++;
        ddF_x += 2;
        f += ddF_x;

        draw_fast_v_line(x0 + x, y0 - y, 2 * y + 1, color);
        draw_fast_v_line(x0 - x, y0 - y, 2 * y + 1, color);
        draw_fast_v_line(x0 + y, y0 - x, 2 * x + 1, color);
        draw_fast_v_line(x0 - y, y0 - x, 2 * x + 1, color);
    }
}

void ST7789::draw_char(int16_t x, int16_t y, char c, uint16_t color, uint16_t bg, uint8_t size)
{
    if (c < 0x20 || c > 0x7E)
        c = '?';
    uint16_t font_idx = (c - 0x20) * 5;

    for (int8_t i = 0; i < 5; i++)
    {
        uint8_t line = font5x7[font_idx + i];
        for (int8_t j = 0; j < 7; j++)
        {
            if (line & 0x01)
            {
                if (size == 1)
                    draw_pixel(x + i, y + j, color);
                else
                    fill_rect(x + i * size, y + j * size, size, size, color);
            }
            else if (bg != color)
            {
                if (size == 1)
                    draw_pixel(x + i, y + j, bg);
                else
                    fill_rect(x + i * size, y + j * size, size, size, bg);
            }
            line >>= 1;
        }
    }
    // 1-pixel spacing column
    if (bg != color)
    {
        if (size == 1)
            draw_fast_v_line(x + 5, y, 7, bg);
        else
            fill_rect(x + 5 * size, y, size, 7 * size, bg);
    }
}

void ST7789::draw_string(int16_t x, int16_t y, const char *str, uint16_t color, uint16_t bg, uint8_t size)
{
    int16_t cur_x = x;
    int16_t cur_y = y;

    while (*str)
    {
        if (*str == '\n')
        {
            cur_x = x;
            cur_y += 8 * size;
        }
        else if (*str == '\r')
        {
            cur_x = x;
        }
        else
        {
            draw_char(cur_x, cur_y, *str, color, bg, size);
            cur_x += 6 * size;
        }
        str++;
    }
}

void ST7789::draw_bitmap(int16_t x, int16_t y, const uint8_t *bitmap, int16_t w, int16_t h, uint16_t color)
{
    if (!bitmap || w <= 0 || h <= 0)
        return;

    int16_t byte_width = (w + 7) / 8;
    uint8_t b = 0;
    uint16_t swapped_color = (color >> 8) | (color << 8);

    for (int16_t j = 0; j < h; j++)
    {
        int16_t py = y + j;
        if (py < 0 || py >= m_height)
            continue;

        uint16_t *row = &m_buffer[(size_t)py * m_width];

        for (int16_t i = 0; i < w; i++)
        {
            if (i & 7)
            {
                b <<= 1;
            }
            else
            {
                b = bitmap[j * byte_width + i / 8];
            }

            if (b & 0x80)
            {
                int16_t px = x + i;
                if (px >= 0 && px < m_width)
                {
                    row[px] = swapped_color;
                }
            }
        }
    }

    mark_dirty(x, y, x + w - 1, y + h - 1);
}

void ST7789::draw_bitmap(int16_t x, int16_t y, const uint8_t *bitmap, int16_t w, int16_t h, uint16_t color, uint16_t bg)
{
    if (!bitmap || w <= 0 || h <= 0)
        return;

    int16_t byte_width = (w + 7) / 8;
    uint8_t b = 0;
    uint16_t swapped_color = (color >> 8) | (color << 8);
    uint16_t swapped_bg = (bg >> 8) | (bg << 8);

    for (int16_t j = 0; j < h; j++)
    {
        int16_t py = y + j;
        if (py < 0 || py >= m_height)
            continue;

        uint16_t *row = &m_buffer[(size_t)py * m_width];

        for (int16_t i = 0; i < w; i++)
        {
            if (i & 7)
            {
                b <<= 1;
            }
            else
            {
                b = bitmap[j * byte_width + i / 8];
            }

            int16_t px = x + i;
            if (px >= 0 && px < m_width)
            {
                row[px] = (b & 0x80) ? swapped_color : swapped_bg;
            }
        }
    }

    mark_dirty(x, y, x + w - 1, y + h - 1);
}

void ST7789::draw_bitmap(int16_t x, int16_t y, const uint8_t *bitmap, const uint8_t *mask, int16_t w, int16_t h, uint16_t color)
{
    if (!bitmap || !mask || w <= 0 || h <= 0)
        return;

    int16_t byte_width = (w + 7) / 8;
    uint8_t b = 0, m = 0;
    uint16_t swapped_color = (color >> 8) | (color << 8);

    for (int16_t j = 0; j < h; j++)
    {
        int16_t py = y + j;
        if (py < 0 || py >= m_height)
            continue;

        uint16_t *row = &m_buffer[(size_t)py * m_width];

        for (int16_t i = 0; i < w; i++)
        {
            if (i & 7)
            {
                b <<= 1;
                m <<= 1;
            }
            else
            {
                b = bitmap[j * byte_width + i / 8];
                m = mask[j * byte_width + i / 8];
            }

            if (m & 0x80)
            {
                if (b & 0x80)
                {
                    int16_t px = x + i;
                    if (px >= 0 && px < m_width)
                    {
                        row[px] = swapped_color;
                    }
                }
            }
        }
    }

    mark_dirty(x, y, x + w - 1, y + h - 1);
}

void ST7789::draw_rgb_bitmap(int16_t x, int16_t y, const uint16_t *bitmap, int16_t w, int16_t h)
{
    if (!bitmap || w <= 0 || h <= 0)
        return;

    for (int16_t row = 0; row < h; ++row)
    {
        int16_t py = y + row;
        if (py < 0 || py >= m_height)
            continue;

        uint16_t *dst = &m_buffer[(size_t)py * m_width];
        const uint16_t *src = &bitmap[(size_t)row * w];

        for (int16_t col = 0; col < w; ++col)
        {
            int16_t px = x + col;
            if (px < 0 || px >= m_width)
                continue;
            uint16_t color = src[col];
            dst[px] = (color >> 8) | (color << 8);
        }
    }

    mark_dirty(x, y, x + w - 1, y + h - 1);
}

void ST7789::draw_rgb_bitmap(int16_t x, int16_t y, const uint16_t *bitmap, const uint8_t *mask, int16_t w, int16_t h)
{
    if (!bitmap || !mask || w <= 0 || h <= 0)
        return;

    int16_t byte_width = (w + 7) / 8;
    uint8_t m = 0;

    for (int16_t row = 0; row < h; ++row)
    {
        int16_t py = y + row;
        if (py < 0 || py >= m_height)
            continue;

        uint16_t *dst = &m_buffer[(size_t)py * m_width];
        const uint16_t *src = &bitmap[(size_t)row * w];

        for (int16_t col = 0; col < w; ++col)
        {
            if (col & 7)
            {
                m <<= 1;
            }
            else
            {
                m = mask[row * byte_width + col / 8];
            }

            if (m & 0x80)
            {
                int16_t px = x + col;
                if (px >= 0 && px < m_width)
                {
                    uint16_t color = src[col];
                    dst[px] = (color >> 8) | (color << 8);
                }
            }
        }
    }

    mark_dirty(x, y, x + w - 1, y + h - 1);
}
