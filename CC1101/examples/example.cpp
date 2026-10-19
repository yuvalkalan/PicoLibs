#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "CC1101.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    const uint PIN_MISO = 16;
    const uint PIN_CSN  = 17;
    const uint PIN_SCK  = 18;
    const uint PIN_MOSI = 19;
    const uint PIN_GDO2 = 20;
    const uint PIN_GDO0 = 21;

    const uint8_t LOCAL_ADDR = 0x01;
    const uint8_t PEER_ADDR  = 0x02;

    printf("Initializing CC1101 on SPI0 (434 MHz, 100 kbps GFSK)...\n");

    CC1101 radio(spi0, PIN_MISO, PIN_CSN, PIN_SCK, PIN_MOSI, PIN_GDO2, PIN_GDO0,
                 CC1101_FREQ_434MHZ, 0x03, 0x00, LOCAL_ADDR);

    radio.init();
    radio.set_output_power_level(10); // +10 dBm maximum power

    printf("CC1101 initialized. Local Address: 0x%02X\n", LOCAL_ADDR);

    uint32_t counter = 0;
    uint32_t last_tx_ms = to_ms_since_boot(get_absolute_time());

    while (true)
    {
        uint32_t now_ms = to_ms_since_boot(get_absolute_time());

        // Transmit beacon packet every 1 second
        if (now_ms - last_tx_ms >= 1000)
        {
            last_tx_ms = now_ms;

            CC1101::Packet tx_pkt;
            char msg_buf[32];
            snprintf(msg_buf, sizeof(msg_buf), "Pico Ping #%lu", counter++);
            uint8_t payload_len = strlen(msg_buf) + 1;

            tx_pkt.header.rx_addr = PEER_ADDR;
            tx_pkt.header.length = sizeof(CC1101::PacketHeader) + payload_len;
            memcpy(tx_pkt.payload, msg_buf, payload_len);

            printf("[TX] Sending: \"%s\" to 0x%02X...\n", msg_buf, PEER_ADDR);
            radio.send_packet(tx_pkt);
        }

        // Check for incoming packets
        if (radio.packet_available())
        {
            CC1101::Packet rx_pkt;
            int8_t rssi_dbm = 0;
            uint8_t lqi = 0;

            if (radio.get_payload(rx_pkt, rssi_dbm, lqi))
            {
                printf("[RX] Received %u bytes from 0x%02X (RSSI: %d dBm, LQI: %u): %s\n",
                       rx_pkt.header.length, rx_pkt.header.tx_addr,
                       rssi_dbm, lqi, (char *)rx_pkt.payload);
            }
        }

        sleep_ms(1);
    }

    return 0;
}
