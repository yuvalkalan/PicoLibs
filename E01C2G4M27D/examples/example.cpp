#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "E01C2G4M27D.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint PIN_CE   = 14;
    const uint PIN_IRQ  = 15;
    const uint PIN_MISO = 16;
    const uint PIN_CSN  = 17;
    const uint PIN_SCK  = 18;
    const uint PIN_MOSI = 19;

    const uint8_t TX_PIPE_ADDR[5] = {'P', 'i', 'c', 'o', '1'};
    const uint8_t RX_PIPE_ADDR[5] = {'P', 'i', 'c', 'o', '2'};

    printf("Initializing E01C2G4M27D 2.4GHz PA+LNA Transceiver...\n");

    E01C2G4M27D radio(spi0, PIN_CE, PIN_CSN, PIN_SCK, PIN_MOSI, PIN_MISO, PIN_IRQ);
    radio.init();

    // 2476 MHz, 250 kbps (long-range), Max power
    radio.set_channel(76);
    radio.set_data_rate(2); // 0: 1Mbps, 1: 2Mbps, 2: 250kbps
    radio.set_PA_level(3);  // 3: Maximum power (+20dBm with external PA)

    radio.open_writing_pipe(TX_PIPE_ADDR);
    radio.open_reading_pipe(1, RX_PIPE_ADDR);
    radio.stop_listening();

    printf("Transceiver configured on channel 76 (2476 MHz) at 250 kbps.\n");

    uint32_t counter = 0;
    while (true)
    {
        char tx_buffer[32];
        snprintf(tx_buffer, sizeof(tx_buffer), "Ping #%lu", counter++);

        printf("[TX] Transmitting: \"%s\"... ", tx_buffer);

        // Send payload and check for hardware Auto-ACK
        if (radio.write(tx_buffer, strlen(tx_buffer) + 1))
        {
            printf("ACK received! (Retries: %u)\n", radio.get_observe_tx() & 0x0F);
        }
        else
        {
            printf("Transmission failed (no ACK received)\n");
        }

        // Briefly listen for return reply
        radio.start_listening();
        uint32_t start_listen_ms = to_ms_since_boot(get_absolute_time());
        while (to_ms_since_boot(get_absolute_time()) - start_listen_ms < 100)
        {
            if (radio.available())
            {
                char rx_buffer[32] = {0};
                radio.read(rx_buffer, sizeof(rx_buffer));
                printf("[RX] Received response: \"%s\" (Carrier > -64dBm: %s)\n",
                       rx_buffer, radio.get_RPD() ? "YES" : "NO");
                break;
            }
            sleep_ms(1);
        }
        radio.stop_listening();

        sleep_ms(1000);
    }

    return 0;
}
