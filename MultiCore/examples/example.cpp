#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/mutex.h"
#include "MultiCore.h"

// Define mutex instances for dual-core synchronization
auto_init_mutex(g_shared_mutex);
auto_init_recursive_mutex(g_recursive_mutex);

volatile int g_shared_counter = 0;

void increment_with_raii_guard()
{
    // ScopedMutex locks g_shared_mutex upon construction
    ScopedMutex lock(&g_shared_mutex);

    g_shared_counter++;

    // Mutex automatically and safely unlocks when exiting this function scope,
    // even if an early return, break, or branch occurs!
}

void core1_worker()
{
    while (true)
    {
        increment_with_raii_guard();
        sleep_ms(5);
    }
}

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    printf("Starting MultiCore RAII lock guard synchronization demo...\n");

    // Launch worker on secondary ARM core
    multicore_launch_core1(core1_worker);

    // Demonstrate nested recursive mutex lock guard
    {
        ScopedMutexRecursive outer_lock(&g_recursive_mutex);
        printf("Acquired outer recursive lock.\n");

        {
            ScopedMutexRecursive inner_lock(&g_recursive_mutex);
            printf("Acquired inner nested recursive lock safely on the same core.\n");
        }
    }

    int read_count = 0;
    while (read_count < 10)
    {
        sleep_ms(100);

        int current_val;
        {
            // Lock shared resource while reading
            ScopedMutex lock(&g_shared_mutex);
            current_val = g_shared_counter;
        }

        printf("Iteration %d: Thread-safe shared counter = %d\n", read_count++, current_val);
    }

    printf("MultiCore demonstration completed successfully.\n");

    while (true)
    {
        tight_loop_contents();
    }

    return 0;
}
