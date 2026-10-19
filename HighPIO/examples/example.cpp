#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "HighPIO.h"

// Define a minimal 1-instruction dummy PIO program for demonstration:
// 'set pins, 1' (0xe001)
static const uint16_t dummy_instructions[] = {
    0xe001 // set pins, 1
};

static const struct pio_program dummy_program = {
    .instructions = dummy_instructions,
    .length = 1,
    .origin = -1,
    .pio_version = 0,
#if PICO_PIO_VERSION > 0
    .used_gpio_ranges = 0
#endif
};

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    printf("Starting HighPIO instruction cache manager example...\n");

    // 1. First driver instance loads the program
    printf("Driver 1 requesting program load into PIO0...\n");
    uint offset1 = pio_add_program_once(pio0, &dummy_program);
    printf("-> Program loaded at instruction memory offset: %u\n", offset1);

    // 2. Second driver instance requests the same program on the same PIO block
    printf("Driver 2 requesting identical program load into PIO0...\n");
    uint offset2 = pio_add_program_once(pio0, &dummy_program);
    printf("-> HighPIO cache returned existing offset: %u (Deduplicated!)\n", offset2);

    if (offset1 == offset2)
    {
        printf("SUCCESS: Instruction slots preserved without duplication!\n");
    }

    // 3. Remove program when drivers terminate
    printf("Shutting down driver... Removing program from PIO memory:\n");
    bool removed = pio_remove_program_cached(pio0, &dummy_program);
    printf("-> Program removed from cache: %s\n", removed ? "YES" : "NO");

    while (true)
    {
        tight_loop_contents();
    }

    return 0;
}
