#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "AckCC1101.h"

// Hardware pin mapping for CC1101 SPI bus
const uint PIN_MISO = 16;
const uint PIN_CSN  = 17;
const uint PIN_SCK  = 18;
const uint PIN_MOSI = 19;
const uint PIN_GDO2 = 20;
const uint PIN_GDO0 = 21;

const uint8_t LOCAL_ADDR = 0x01;
const uint8_t PEER_ADDR  = 0x02;

// Connectionless radio instance with default target address
AckCC1101 radio(spi0, PIN_MISO, PIN_CSN, PIN_SCK, PIN_MOSI, PIN_GDO2, PIN_GDO0,
                CC1101_FREQ_434MHZ, 0x05, 0x00, LOCAL_ADDR, PEER_ADDR);

// Core 1 continuously processes incoming RF packets, generates ACKs, and manages single-shot transmissions
void core1_worker()
{
    while (true)
    {
        radio.update();
        sleep_us(100);
    }
}

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    printf("Starting AckCC1101 single-packet datagram example (no retries, ACK checking enabled)...\n");
    radio.init();

    // Set ACK timeout window to 25 ms
    radio.set_ack_timeout_ms(25);

    multicore_launch_core1(core1_worker);

    printf("Radio operational. Ready to transmit and receive datagrams.\n");

    // Example 1: Demonstrating single-packet size enforcement (cannot exceed ACK_MAX_PAYLOAD_SIZE)
    printf("\n--- Test 1: Overflow Protection ---\n");
    AckCC1101::Msg oversized_msg;
    oversized_msg.length = 70; // Exceeds ACK_MAX_PAYLOAD_SIZE (57)
    if (!radio.send(oversized_msg))
    {
        printf("[SUCCESS] Oversized packet (%u bytes) correctly rejected with error code %d!\n",
               oversized_msg.length, static_cast<int>(radio.get_last_error()));
    }

    // Example 2: Sending single-shot datagrams with ACK checking
    printf("\n--- Test 2: Single-Shot Datagram Transmission with ACK Checking ---\n");
    int packet_counter = 0;
    while (true)
    {
        if (radio.is_idle())
        {
            // Report whether the previous packet received an ACK
            if (packet_counter > 0)
            {
                if (radio.was_last_packet_acked())
                {
                    printf("[STATUS] Previous packet #%d was ACKNOWLEDGED (ACK ID %u)\n",
                           packet_counter - 1, radio.get_last_acked_id());
                }
                else
                {
                    printf("[STATUS] Previous packet #%d timed out without ACK (unacknowledged, not retried)\n",
                           packet_counter - 1);
                }
            }

            AckCC1101::Msg msg;
            char payload_text[ACK_MAX_PAYLOAD_SIZE];
            snprintf(payload_text, sizeof(payload_text), "Telemetry #%d", packet_counter++);
            msg.length = static_cast<uint8_t>(strlen(payload_text) + 1);
            memcpy(msg.data, payload_text, msg.length);

            printf("[TX] Sending single-shot datagram #%d (%u bytes) to 0x%02X...\n",
                   packet_counter - 1, msg.length, PEER_ADDR);

            radio.send(PEER_ADDR, msg);
            sleep_ms(500);
        }

        // Check if incoming datagrams have arrived
        if (radio.have_data())
        {
            AckCC1101::Msg rx_msg;
            if (radio.receive(rx_msg, 10))
            {
                printf("[RX] Received %u bytes from 0x%02X (RSSI: %d dBm): %s\n",
                       rx_msg.length, rx_msg.sender_addr, rx_msg.rssi, (char *)rx_msg.data);
            }
        }

        sleep_ms(10);
    }

    return 0;
}
