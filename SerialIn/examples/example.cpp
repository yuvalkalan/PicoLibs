#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "SerialIn.h"

int main()
{
    stdio_init_all();

    // Block execution until the serial console is connected (up to 5000 ms)
    // to ensure no startup messages are missed
    wait_for_serial(5000);

    // Launch SerialIn background task on Core 1
    multicore_launch_core1(serial_core);

    printf("============================================================\n");
    printf("   SerialIn Developer Hotkeys Active on Core 1              \n");
    printf("   - Press [Ctrl + C] in this terminal to jump to BOOTSEL  \n");
    printf("   - Press [Ctrl + D] in this terminal to reboot via WDT   \n");
    printf("============================================================\n");

    int counter = 0;
    while (true)
    {
        printf("[Core 0] System running normally: tick #%d\n", counter++);
        sleep_ms(1000);
    }

    return 0;
}
