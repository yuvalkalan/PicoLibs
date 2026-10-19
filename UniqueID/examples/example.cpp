#include <stdio.h>
#include "pico/stdlib.h"
#include "UniqueID.h"
#include "Logger.h"

// Example hardware IDs discovered using print_id() on two distinct boards
pico_unique_board_id_t SERVER_HARDWARE_ID = {{0xC4, 0xF3, 0xB0, 0x07, 0xB8, 0xAB, 0xC3, 0xE8}};
pico_unique_board_id_t CLIENT_HARDWARE_ID = {{0xA2, 0x04, 0xC4, 0x42, 0xD4, 0x33, 0x1A, 0x97}};

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    Logger::print(LogLevel::INFO, "=== UniqueID Hardware Identification Demo ===\n");

    // 1. Fetch and log the unique 64-bit factory silicon ID
    print_id();

    // 2. Automatically assign runtime roles based on physical hardware ID
    if (check_id(&SERVER_HARDWARE_ID))
    {
        Logger::print(LogLevel::INFO, "Role Assigned: PRIMARY SERVER / BASE STATION\n");
        Logger::print(LogLevel::DEBUG, "Binding to local radio address 0x01...\n");
    }
    else if (check_id(&CLIENT_HARDWARE_ID))
    {
        Logger::print(LogLevel::INFO, "Role Assigned: REMOTE CLIENT / DRONE NODE\n");
        Logger::print(LogLevel::DEBUG, "Binding to local radio address 0x02...\n");
    }
    else
    {
        Logger::print(LogLevel::WARNING, "Unregistered hardware ID. Falling back to default guest profile.\n");
    }

    while (true)
    {
        sleep_ms(1000);
    }

    return 0;
}
