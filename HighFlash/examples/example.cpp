#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "HighFlash.h"

struct DeviceConfiguration
{
    uint32_t magic_header;
    uint32_t boot_counter;
    float calibration_gain;
    char device_name[32];
};

#define CONFIG_MAGIC 0x5049434F // "PICO"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    printf("Starting HighFlash persistent memory example...\n");

    // Allocate sector-aligned buffer in flash for configuration data
    HighFlash flash_cfg(sizeof(DeviceConfiguration));

    printf("Flash Buffer Allocated: Offset = 0x%08lX, Size = %zu bytes (Sector-Aligned)\n",
           (unsigned long)flash_cfg.get_offset(), flash_cfg.get_size());

    DeviceConfiguration current_cfg;

    // Read existing data directly from memory-mapped XIP flash
    flash_cfg.read((uint8_t *)&current_cfg, sizeof(DeviceConfiguration));

    if (current_cfg.magic_header != CONFIG_MAGIC)
    {
        printf("No valid configuration found. Initializing defaults...\n");

        current_cfg.magic_header = CONFIG_MAGIC;
        current_cfg.boot_counter = 1;
        current_cfg.calibration_gain = 1.05f;
        strncpy(current_cfg.device_name, "PicoNode-Alpha", sizeof(current_cfg.device_name));

        // Erase sector before writing new contents
        printf("Erasing flash sector...\n");
        flash_cfg.erase();

        printf("Writing configuration to flash...\n");
        flash_cfg.write((const uint8_t *)&current_cfg, sizeof(DeviceConfiguration));
        printf("Defaults saved successfully!\n");
    }
    else
    {
        current_cfg.boot_counter++;
        printf("Configuration loaded! Boot count: %lu | Device: %s | Gain: %.3f\n",
               (unsigned long)current_cfg.boot_counter,
               current_cfg.device_name,
               current_cfg.calibration_gain);

        // Update boot count
        flash_cfg.erase();
        flash_cfg.write((const uint8_t *)&current_cfg, sizeof(DeviceConfiguration));
        printf("Updated boot count saved.\n");
    }

    while (true)
    {
        tight_loop_contents();
    }

    return 0;
}
