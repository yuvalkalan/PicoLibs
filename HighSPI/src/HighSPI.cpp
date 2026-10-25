#include "HighSPI.h"

uint8_t HighSPI::strobe(uint8_t cmd)
{
    select();
    uint8_t rx = 0;
    spi_write_read_blocking(m_spi, &cmd, &rx, 1);
    deselect();
    return rx;
}

void HighSPI::write_single_byte(uint8_t address, const uint8_t data)
{
    select();
    uint8_t address_byte = address;
    spi_write_blocking(m_spi, &address_byte, 1);
    spi_write_blocking(m_spi, &data, 1);
    deselect();
}

uint8_t HighSPI::read_single_byte(uint8_t address)
{
    uint8_t data;
    select();
    uint8_t address_byte = address;
    spi_write_blocking(m_spi, &address_byte, 1);
    spi_read_blocking(m_spi, 0x00, &data, 1);
    deselect();
    return data;
}

void HighSPI::write_burst(uint8_t address, const uint8_t *buffer, size_t bytes)
{
    uint8_t addr = address;
    select();
    spi_write_blocking(m_spi, &addr, 1);
    spi_write_blocking(m_spi, buffer, bytes);
    deselect();
}

void HighSPI::read_burst(uint8_t address, uint8_t *buffer, uint8_t bytes)
{
    uint8_t addr = address;
    select();
    spi_write_blocking(m_spi, &addr, 1);           // Send register address
    spi_read_blocking(m_spi, 0x00, buffer, bytes); // Read result
    deselect();
}

bool HighSPI::s_bus_initialized[NUM_SPIS] = {false, false};

HighSPI::HighSPI(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi, uint baudrate)
    : m_spi(spi), m_miso(miso), m_csn(csn), m_sck(sck), m_mosi(mosi), m_baudrate(baudrate)
{
}

HighSPI::HighSPI(spi_inst_t *spi, uint sck, uint mosi, uint baudrate)
    : m_spi(spi), m_miso(HIGHSPI_PIN_UNUSED), m_csn(HIGHSPI_PIN_UNUSED), m_sck(sck), m_mosi(mosi), m_baudrate(baudrate)
{
}

void HighSPI::init_spi(bool force)
{
    uint idx = (m_spi == spi1) ? 1 : 0;
    bool should_init_bus = false;

    uint32_t ints = save_and_disable_interrupts();
    if (!s_bus_initialized[idx] || force)
    {
        s_bus_initialized[idx] = true;
        should_init_bus = true;
    }
    restore_interrupts(ints);

    if (should_init_bus)
    {
        // Initialize shared SPI bus peripheral and shared pins (MISO, MOSI, SCK)
        spi_init(m_spi, m_baudrate);
        if (m_miso != HIGHSPI_PIN_UNUSED)
        {
            gpio_set_function(m_miso, GPIO_FUNC_SPI);
        }
        gpio_set_function(m_mosi, GPIO_FUNC_SPI);
        gpio_set_function(m_sck, GPIO_FUNC_SPI);
    }

    // Configure Chip Select (CS) pin for this specific device instance (if configured)
    if (m_csn != HIGHSPI_PIN_UNUSED)
    {
        gpio_init(m_csn);
        gpio_set_dir(m_csn, GPIO_OUT);
        deselect();
    }
}

bool HighSPI::is_bus_initialized(spi_inst_t *spi)
{
    uint idx = (spi == spi1) ? 1 : 0;
    return s_bus_initialized[idx];
}

void HighSPI::reset_bus_state(spi_inst_t *spi)
{
    uint idx = (spi == spi1) ? 1 : 0;
    uint32_t ints = save_and_disable_interrupts();
    s_bus_initialized[idx] = false;
    restore_interrupts(ints);
}
