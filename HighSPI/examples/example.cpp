#include <stdio.h>
#include "pico/stdlib.h"
#include "HighSPI.h"

/**
 * @brief Example custom SPI sensor/transceiver driver built using HighSPI as a base class.
 * Demonstrates hardware strobes, single byte reads/writes, burst operations, and CSn handling.
 */
class ExampleSPIDevice : public HighSPI
{
public:
    ExampleSPIDevice(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi, uint baudrate)
        : HighSPI(spi, miso, csn, sck, mosi, baudrate) {}

    void init()
    {
        // Initializes SPI peripheral, sets GPIO pin functions, and configures CSn
        init_spi();
    }

    uint8_t send_strobe(uint8_t cmd)
    {
        return strobe(cmd);
    }

    void write_register(uint8_t reg, uint8_t value)
    {
        write_single_byte(reg, value);
    }

    uint8_t read_register(uint8_t reg)
    {
        return read_single_byte(reg);
    }

    void write_buffer(uint8_t reg, const uint8_t *data, size_t length)
    {
        write_burst(reg, data, length);
    }

    void read_buffer(uint8_t reg, uint8_t *dest, uint8_t length)
    {
        read_burst(reg, dest, length);
    }
};

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint PIN_MISO = 16;
    const uint PIN_CSN  = 17;
    const uint PIN_SCK  = 18;
    const uint PIN_MOSI = 19;
    const uint BAUDRATE = 10000000; // 10 MHz

    printf("Starting HighSPI wrapper example on SPI0 (MISO: %u, SCK: %u, MOSI: %u)...\n",
           PIN_MISO, PIN_SCK, PIN_MOSI);
    printf("Is SPI0 bus initialized before first dev? %s\n", HighSPI::is_bus_initialized(spi0) ? "yes" : "no");

    // First device on spi0 with CSn on pin 17
    ExampleSPIDevice dev1(spi0, PIN_MISO, PIN_CSN, PIN_SCK, PIN_MOSI, BAUDRATE);
    dev1.init();
    printf("Is SPI0 bus initialized after first dev? %s\n", HighSPI::is_bus_initialized(spi0) ? "yes" : "no");

    // Second device sharing spi0 with its own CSn on pin 20
    const uint PIN_CSN_DEV2 = 20;
    ExampleSPIDevice dev2(spi0, PIN_MISO, PIN_CSN_DEV2, PIN_SCK, PIN_MOSI, BAUDRATE);
    dev2.init(); // Safely skips SPI clock/pin reinit, only configures dev2's CSn pin to high
    printf("Second SPI device initialized with independent CSn (pin %u) without bus reset.\n", PIN_CSN_DEV2);

    // 1. Send single-byte command strobe (e.g. Reset or NOP)
    printf("Sending strobe command 0x3D (NOP) to dev1...\n");
    uint8_t status = dev1.send_strobe(0x3D);
    printf("Status byte response: 0x%02X\n", status);

    // 2. Write and read a single configuration register
    printf("Writing 0xAA to register 0x05...\n");
    dev1.write_register(0x05, 0xAA);

    printf("Reading from register 0x05...\n");
    uint8_t reg_val = dev1.read_register(0x05);
    printf("Register 0x05 value: 0x%02X\n", reg_val);

    // 3. Perform a burst write and read
    uint8_t tx_burst[4] = {0x10, 0x20, 0x30, 0x40};
    printf("Writing 4-byte burst payload to address 0x15...\n");
    dev1.write_buffer(0x15, tx_burst, sizeof(tx_burst));

    uint8_t rx_burst[4] = {0};
    printf("Reading 4-byte burst from address 0x15...\n");
    dev1.read_buffer(0x15, rx_burst, sizeof(rx_burst));

    printf("Received burst: [0x%02X, 0x%02X, 0x%02X, 0x%02X]\n",
           rx_burst[0], rx_burst[1], rx_burst[2], rx_burst[3]);

    while (true)
    {
        tight_loop_contents();
    }

    return 0;
}
