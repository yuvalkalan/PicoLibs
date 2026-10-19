#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "ConnectCC1101.h"

// Hardware pin mapping for CC1101 SPI bus
const uint PIN_MISO = 16;
const uint PIN_CSN  = 17;
const uint PIN_SCK  = 18;
const uint PIN_MOSI = 19;
const uint PIN_GDO2 = 20;
const uint PIN_GDO0 = 21;

const uint8_t LOCAL_ADDR  = 0x01;
const uint8_t SERVER_ADDR = 0x02;

ConnectCC1101 radio(spi0, PIN_MISO, PIN_CSN, PIN_SCK, PIN_MOSI, PIN_GDO2, PIN_GDO0,
                    CC1101_FREQ_434MHZ, 0x05, 0x00, LOCAL_ADDR);

// Core 1 continuously processes protocol ACKs, retransmissions, and incoming packets
void core1_worker()
{
    while (true)
    {
        if (radio.is_connected())
        {
            radio.update();
        }
        sleep_us(250);
    }
}

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    printf("Starting ConnectCC1101 reliable transport example...\n");
    radio.init();

    multicore_launch_core1(core1_worker);

    printf("Attempting connection to server node 0x%02X...\n", SERVER_ADDR);
    while (!radio.connect(SERVER_ADDR, 3000))
    {
        printf("Handshake timed out. Retrying in 1s...\n");
        sleep_ms(1000);
    }

    printf("Connected! Sending large fragmented messages...\n");

    int msg_index = 0;
    while (radio.is_connected())
    {
        if (radio.is_idle())
        {
            ConnectCC1101::Msg tx_msg;
            char buffer[256];
            snprintf(buffer, sizeof(buffer),
                     "Fragmented Message #%d: The quick brown fox jumps over the lazy dog. "
                     "Reliable Sub-GHz TCP transport verification payload padding test string.",
                     msg_index++);

            tx_msg.length = strlen(buffer) + 1;
            memcpy(tx_msg.data, buffer, tx_msg.length);

            printf("[TX] Sending message #%d (%u bytes, split across multiple RF packets)...\n",
                   msg_index - 1, tx_msg.length);

            radio.send(tx_msg);
            sleep_ms(2000);
        }

        // Check if any incoming messages have arrived from server
        if (radio.have_data())
        {
            ConnectCC1101::Msg rx_msg;
            if (radio.receive(rx_msg, 2000))
            {
                printf("[RX] Received reassembled message (%u bytes): %s\n",
                       rx_msg.length, (char *)rx_msg.data);
            }
        }

        sleep_ms(10);
    }

    printf("Disconnected from server.\n");
    return 0;
}
