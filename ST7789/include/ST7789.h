#pragma once

#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"
#include "HighSPI.h"
#include <string.h>
#include <stddef.h>

#ifndef NUM_DMA_CHANNELS
#define NUM_DMA_CHANNELS 16
#endif

// ST7789 Command Definitions
#define ST7789_NOP       0x00
#define ST7789_SWRESET   0x01
#define ST7789_RDDID     0x04
#define ST7789_RDDST     0x09
#define ST7789_SLPIN     0x10
#define ST7789_SLPOUT    0x11
#define ST7789_PTLON     0x12
#define ST7789_NORON     0x13
#define ST7789_INVOFF    0x20
#define ST7789_INVON     0x21
#define ST7789_DISPOFF   0x28
#define ST7789_DISPON    0x29
#define ST7789_CASET     0x2A
#define ST7789_RASET     0x2B
#define ST7789_RAMWR     0x2C
#define ST7789_RAMRD     0x2E
#define ST7789_PTLAR     0x30
#define ST7789_VSCRDEF   0x33
#define ST7789_TEOFF     0x34
#define ST7789_TEON      0x35
#define ST7789_MADCTL    0x36
#define ST7789_VSCRSADD  0x37
#define ST7789_IDMOFF    0x38
#define ST7789_IDMON     0x39
#define ST7789_COLMOD    0x3A

// ST7789 MADCTL bits
#define ST7789_MADCTL_MY  0x80 ///< Row address order (bottom-to-top when set)
#define ST7789_MADCTL_MX  0x40 ///< Column address order (right-to-left when set)
#define ST7789_MADCTL_MV  0x20 ///< Row/Column exchange (reverse order)
#define ST7789_MADCTL_ML  0x10 ///< Scan direction
#define ST7789_MADCTL_RGB 0x00 ///< RGB order
#define ST7789_MADCTL_BGR 0x08 ///< BGR order
#define ST7789_MADCTL_MH  0x04 ///< Horizontal display data latch order

namespace ST7789Colors
{
    constexpr uint16_t BLACK        = 0x0000;
    constexpr uint16_t NAVY         = 0x000F;
    constexpr uint16_t DARK_GREEN   = 0x03E0;
    constexpr uint16_t DARK_CYAN    = 0x03EF;
    constexpr uint16_t MAROON       = 0x7800;
    constexpr uint16_t PURPLE       = 0x780F;
    constexpr uint16_t OLIVE        = 0x7BE0;
    constexpr uint16_t LIGHT_GREY   = 0xC618;
    constexpr uint16_t DARK_GREY    = 0x7BEF;
    constexpr uint16_t BLUE         = 0x001F;
    constexpr uint16_t GREEN        = 0x07E0;
    constexpr uint16_t CYAN         = 0x07FF;
    constexpr uint16_t RED          = 0xF800;
    constexpr uint16_t MAGENTA      = 0xF81F;
    constexpr uint16_t YELLOW       = 0xFFE0;
    constexpr uint16_t WHITE        = 0xFFFF;
    constexpr uint16_t ORANGE       = 0xFD20;
    constexpr uint16_t GREEN_YELLOW = 0xAFE5;
    constexpr uint16_t PINK         = 0xF81F;
}

/**
 * @brief Driver class for the ST7789 TFT LCD controller with DMA and dirty-rectangle rendering.
 * 
 * Utilizes the HighSPI library for hardware SPI management.
 * By default, this module does NOT include CS or MISO pins, matching common ST7789 breakout boards.
 * All graphics primitives draw into an internal RAM buffer.
 * Physical updates to the screen occur only when update() is invoked, which transmits only the dirty
 * bounding rectangle via non-blocking DMA. If update() is invoked while a transfer is in progress,
 * the call is ignored.
 */
class ST7789 : public HighSPI
{
public:
    /**
     * @brief Configuration struct for customizable initialization.
     * By default, CS and MISO are set to PIN_UNUSED.
     */
    struct Config
    {
        spi_inst_t *spi = spi0;         ///< SPI instance (spi0 or spi1)
        uint sck = 0;                   ///< SPI clock GPIO pin (SCL)
        uint mosi = 0;                  ///< SPI MOSI GPIO pin (SDA)
        uint dc = 0;                    ///< Data/Command GPIO pin (DC)
        uint rst = PIN_UNUSED;          ///< Reset GPIO pin (optional)
        uint bl = PIN_UNUSED;           ///< Backlight GPIO pin (optional)
        uint cs = PIN_UNUSED;           ///< Chip Select GPIO pin (default: not included)
        uint miso = PIN_UNUSED;         ///< MISO GPIO pin (default: not included)
        uint16_t width = 240;           ///< Display width in pixels
        uint16_t height = 240;          ///< Display height in pixels
        uint baudrate = 62'500'000;     ///< SPI baudrate in Hz (default 62.5MHz)
        int dma_chan = -1;              ///< DMA channel (-1 for auto-claim)
        uint16_t *external_buffer = nullptr; ///< Optional external frame buffer pointer
    };

    /**
     * @brief Helper to convert 8-bit RGB channels to 16-bit RGB565.
     */
    static constexpr uint16_t color565(uint8_t r, uint8_t g, uint8_t b)
    {
        return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
    }

private:
    uint m_dc;
    uint m_rst;
    uint m_bl;
    uint16_t m_width;
    uint16_t m_height;
    uint16_t m_col_offset;
    uint16_t m_row_offset;
    uint8_t m_rotation;

    int m_dma_chan;
    bool m_dma_claimed;
    volatile bool m_busy;

    uint16_t *m_buffer;
    bool m_buffer_allocated;

    // Dirty bounding box
    bool m_dirty;
    int16_t m_dirty_x_min;
    int16_t m_dirty_y_min;
    int16_t m_dirty_x_max;
    int16_t m_dirty_y_max;

    // Active transfer rectangle
    int16_t m_tx_x_min;
    int16_t m_tx_y_min;
    int16_t m_tx_x_max;
    int16_t m_tx_y_max;
    volatile uint16_t m_dma_cur_line;
    volatile uint16_t m_dma_total_lines;

    static ST7789 *s_dma_instances[NUM_DMA_CHANNELS];
    static void dma_irq_handler();
    void handle_dma_irq();

    void write_command(uint8_t cmd);
    void write_data(const uint8_t *data, size_t length);
    void write_data_byte(uint8_t data);
    void set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
    void mark_dirty(int16_t x0, int16_t y0, int16_t x1, int16_t y1);

public:
    /**
     * @brief Default constructor: does not include CS or MISO pins.
     * @param spi Hardware SPI peripheral instance (spi0 or spi1).
     * @param sck GPIO pin for SPI Clock (SCL).
     * @param mosi GPIO pin for SPI MOSI (SDA).
     * @param dc GPIO pin for Data/Command selection.
     * @param rst GPIO pin for Display Reset (or PIN_UNUSED if not connected).
     * @param bl GPIO pin for Backlight enable (or PIN_UNUSED if not connected).
     * @param width Display width in pixels (default: 240).
     * @param height Display height in pixels (default: 240).
     * @param baudrate SPI clock frequency in Hz (default: 62.5MHz).
     * @param dma_chan DMA channel to use (-1 to auto-claim).
     * @param external_buffer Optional user-provided buffer (size width * height * 2 bytes).
     */
    ST7789(spi_inst_t *spi, uint sck, uint mosi, uint dc, uint rst = PIN_UNUSED, uint bl = PIN_UNUSED,
           uint16_t width = 240, uint16_t height = 240, uint baudrate = 62'500'000, int dma_chan = -1,
           uint16_t *external_buffer = nullptr);

    /**
     * @brief Constructor using configuration struct (allows setting CS and MISO if desired).
     */
    explicit ST7789(const Config &config);

    /**
     * @brief Destructor. Waits for pending DMA transfers and releases claimed resources.
     */
    ~ST7789();

    /**
     * @brief Initializes SPI, GPIOs, DMA channel, and sends ST7789 setup sequence.
     */
    void init();

    /**
     * @brief Hardware (or software fallback) reset of the display controller.
     */
    void reset();

    /**
     * @brief Sets screen orientation (0: 0 deg, 1: 90 deg, 2: 180 deg, 3: 270 deg).
     */
    void set_rotation(uint8_t rotation);

    /**
     * @brief Sets hardware column and row offsets (for non-standard glass cuts / offsets).
     */
    void set_offset(uint16_t col_offset, uint16_t row_offset);

    /**
     * @brief Controls display color inversion (required by most ST7789 IPS panels).
     */
    void set_inversion(bool invert);

    /**
     * @brief Controls backlight GPIO state if backlight pin is configured.
     */
    void set_backlight(bool on);

    /**
     * @brief Puts display to sleep or wakes it up.
     */
    void sleep(bool enable);

    // ========================================================
    // Framebuffer & Update operations
    // ========================================================

    /**
     * @brief Asynchronously pushes dirty screen contents to the display via DMA.
     * 
     * If a previous update is still in progress, this call is ignored.
     * Updates only the minimal rectangular area whose content has changed since the last update.
     */
    void update();

    /**
     * @brief Checks if a DMA update is currently in progress.
     * @return true if currently transferring, false if idle.
     */
    bool is_busy();

    /**
     * @brief Blocks until the current DMA update completes.
     */
    void wait_for_update();

    /**
     * @brief Marks the entire screen buffer as dirty, forcing full update on next update().
     */
    void invalidate();

    /**
     * @brief Marks a specific rectangular region as dirty.
     */
    void invalidate_rect(int16_t x, int16_t y, int16_t w, int16_t h);

    /**
     * @brief Checks whether the buffer contains changes not yet updated to the screen.
     */
    bool is_dirty() const { return m_dirty; }

    /**
     * @brief Returns a direct pointer to the 16-bit RGB565 framebuffer.
     */
    uint16_t *get_buffer() { return m_buffer; }
    const uint16_t *get_buffer() const { return m_buffer; }
    size_t get_buffer_size() const { return (size_t)m_width * m_height * sizeof(uint16_t); }
    uint16_t get_width() const { return m_width; }
    uint16_t get_height() const { return m_height; }

    // ========================================================
    // Drawing operations (Buffer only, physical display unaffected until update())
    // ========================================================

    /**
     * @brief Clears the entire buffer to a single RGB565 color (defaults to black).
     */
    void clear(uint16_t color = ST7789Colors::BLACK);

    /**
     * @brief Fills the entire buffer with an RGB565 color.
     */
    void fill(uint16_t color) { clear(color); }

    /**
     * @brief Sets an individual pixel color in the buffer.
     */
    void draw_pixel(int16_t x, int16_t y, uint16_t color);

    /**
     * @brief Retrieves the color of an individual pixel from the buffer.
     */
    uint16_t get_pixel(int16_t x, int16_t y) const;

    /**
     * @brief Draws a line between two points using Bresenham's algorithm.
     */
    void draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);

    /**
     * @brief Draws a horizontal line quickly.
     */
    void draw_fast_h_line(int16_t x, int16_t y, int16_t w, uint16_t color);

    /**
     * @brief Draws a vertical line quickly.
     */
    void draw_fast_v_line(int16_t x, int16_t y, int16_t h, uint16_t color);

    /**
     * @brief Draws an unfilled rectangle.
     */
    void draw_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);

    /**
     * @brief Draws a filled rectangle.
     */
    void fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);

    /**
     * @brief Draws an unfilled circle.
     */
    void draw_circle(int16_t x0, int16_t y0, int16_t r, uint16_t color);

    /**
     * @brief Draws a filled circle.
     */
    void fill_circle(int16_t x0, int16_t y0, int16_t r, uint16_t color);

    /**
     * @brief Draws a single ASCII character using the built-in 5x7 font.
     */
    void draw_char(int16_t x, int16_t y, char c, uint16_t color, uint16_t bg = ST7789Colors::BLACK, uint8_t size = 1);

    /**
     * @brief Draws a null-terminated string using the built-in 5x7 font.
     */
    void draw_string(int16_t x, int16_t y, const char *str, uint16_t color, uint16_t bg = ST7789Colors::BLACK, uint8_t size = 1);

    /**
     * @brief Draws a 1-bit monochrome bitmap (transparent background), matching Arduino tft.drawBitmap().
     * @param x Top-left X coordinate.
     * @param y Top-left Y coordinate.
     * @param bitmap Pointer to 1-bit per pixel byte array (MSB first, padded to whole bytes per row).
     * @param w Width of bitmap in pixels.
     * @param h Height of bitmap in pixels.
     * @param color Foreground RGB565 color for '1' bits.
     */
    void draw_bitmap(int16_t x, int16_t y, const uint8_t *bitmap, int16_t w, int16_t h, uint16_t color);

    /**
     * @brief Draws a 1-bit monochrome bitmap with explicit foreground and background colors, matching Arduino tft.drawBitmap().
     * @param x Top-left X coordinate.
     * @param y Top-left Y coordinate.
     * @param bitmap Pointer to 1-bit per pixel byte array (MSB first, padded to whole bytes per row).
     * @param w Width of bitmap in pixels.
     * @param h Height of bitmap in pixels.
     * @param color Foreground RGB565 color for '1' bits.
     * @param bg Background RGB565 color for '0' bits.
     */
    void draw_bitmap(int16_t x, int16_t y, const uint8_t *bitmap, int16_t w, int16_t h, uint16_t color, uint16_t bg);

    /**
     * @brief Draws a 1-bit monochrome bitmap with a transparency mask, matching Arduino tft.drawBitmap().
     * @param x Top-left X coordinate.
     * @param y Top-left Y coordinate.
     * @param bitmap Pointer to 1-bit per pixel byte array.
     * @param mask Pointer to 1-bit per pixel mask byte array ('1' = render, '0' = skip).
     * @param w Width of bitmap in pixels.
     * @param h Height of bitmap in pixels.
     * @param color Foreground RGB565 color.
     */
    void draw_bitmap(int16_t x, int16_t y, const uint8_t *bitmap, const uint8_t *mask, int16_t w, int16_t h, uint16_t color);

    /**
     * @brief Draws a 16-bit RGB565 color bitmap into the buffer.
     * @param x Top-left X coordinate.
     * @param y Top-left Y coordinate.
     * @param bitmap Pointer to array of w * h RGB565 words.
     * @param w Width of bitmap in pixels.
     * @param h Height of bitmap in pixels.
     */
    void draw_rgb_bitmap(int16_t x, int16_t y, const uint16_t *bitmap, int16_t w, int16_t h);

    /**
     * @brief Draws a 16-bit RGB565 color bitmap with a 1-bit transparency mask.
     * @param x Top-left X coordinate.
     * @param y Top-left Y coordinate.
     * @param bitmap Pointer to array of w * h RGB565 words.
     * @param mask Pointer to 1-bit per pixel mask byte array ('1' = render, '0' = skip).
     * @param w Width of bitmap in pixels.
     * @param h Height of bitmap in pixels.
     */
    void draw_rgb_bitmap(int16_t x, int16_t y, const uint16_t *bitmap, const uint8_t *mask, int16_t w, int16_t h);

    /**
     * @brief Overload for 16-bit RGB565 bitmap drawing.
     */
    void draw_bitmap(int16_t x, int16_t y, const uint16_t *bitmap, int16_t w, int16_t h)
    {
        draw_rgb_bitmap(x, y, bitmap, w, h);
    }

    /**
     * @brief Overload for 16-bit RGB565 bitmap drawing with (x, y, w, h, bitmap) order.
     */
    void draw_bitmap(int16_t x, int16_t y, int16_t w, int16_t h, const uint16_t *bitmap)
    {
        draw_rgb_bitmap(x, y, bitmap, w, h);
    }
};
