#include <stdio.h>
#include "pico/stdlib.h"
#include "HighI2C.h"

/**
 * @brief Example custom sensor driver built using HighI2C as a base class.
 * Demonstrates single-byte commands, register reads/writes, and burst transfers.
 */
class ExampleI2CDevice : public HighI2C
{
public:
    ExampleI2CDevice(i2c_inst_t *i2c, uint8_t dev_addr, uint sda_pin, uint scl_pin, uint baudrate)
        : HighI2C(i2c, dev_addr, sda_pin, scl_pin, baudrate) {}

    void init()
    {
        // Initializes hardware I2C port, sets pin mux, and turns on internal pull-ups
        init_i2c();
    }

    void write_device_register(uint8_t reg, uint8_t value)
    {
        write_single_byte(reg, value);
    }

    uint8_t read_device_register(uint8_t reg)
    {
        return read_single_byte(reg);
    }

    void write_device_burst(uint8_t reg, const uint8_t *data, size_t length)
    {
        write_burst(reg, data, length, true);
    }

    void read_device_burst(uint8_t reg, uint8_t *buffer, size_t length)
    {
        read_burst(reg, buffer, length);
    }
};

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint SDA_PIN = 4;
    const uint SCL_PIN = 5;
    const uint8_t TARGET_ADDR = 0x68; // Example target device address

    printf("Starting HighI2C wrapper example on I2C0 (SDA: %u, SCL: %u)...\n", SDA_PIN, SCL_PIN);
    printf("Is I2C0 bus initialized before first dev? %s\n", HighI2C::is_bus_initialized(i2c0) ? "yes" : "no");

    // First device on i2c0: performs hardware bus init
    ExampleI2CDevice dev(i2c0, TARGET_ADDR, SDA_PIN, SCL_PIN, 400000);
    dev.init();
    printf("Is I2C0 bus initialized after first dev? %s\n", HighI2C::is_bus_initialized(i2c0) ? "yes" : "no");

    // Second device sharing the same i2c0 bus: automatically skips hardware bus re-initialization
    const uint8_t TARGET_ADDR_2 = 0x69;
    ExampleI2CDevice dev2(i2c0, TARGET_ADDR_2, SDA_PIN, SCL_PIN, 400000);
    dev2.init(); // Safely no-ops peripheral init, prevents bus glitch
    printf("Second device on I2C0 initialized without bus reset.\n");

    printf("Writing single byte to register 0x10...\n");
    dev.write_device_register(0x10, 0x55);

    printf("Reading single byte from register 0x10...\n");
    uint8_t val = dev.read_device_register(0x10);
    printf("Read value: 0x%02X\n", val);

    uint8_t burst_data[4] = {0x01, 0x02, 0x03, 0x04};
    printf("Writing 4-byte burst to register 0x20...\n");
    dev.write_device_burst(0x20, burst_data, sizeof(burst_data));

    uint8_t rx_burst[4] = {0};
    printf("Reading 4-byte burst from register 0x20...\n");
    dev.read_device_burst(0x20, rx_burst, sizeof(rx_burst));

    printf("Burst contents: [0x%02X, 0x%02X, 0x%02X, 0x%02X]\n",
           rx_burst[0], rx_burst[1], rx_burst[2], rx_burst[3]);

    while (true)
    {
        tight_loop_contents();
    }

    return 0;
}
