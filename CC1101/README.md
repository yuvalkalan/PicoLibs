# CC1101

High-performance driver for Texas Instruments CC1101 Sub-1GHz RF Transceiver on Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

The **CC1101** library provides a full-featured packet-based radio driver over SPI. It inherits from `HighSPI` and handles register configuration, frequency synthesizers, modulation formats (GFSK, MSK, OOK), hardware address filtering, automated CRC verification, RSSI calculation, and FIFO overflow recovery.

It also serves as the physical link layer for `TCPCC1101` (reliable connection-oriented transport) and `AckCC1101` (connectionless acknowledged datagram transport).

## Features

- **Multi-Band Support**:
  - `CC1101_FREQ_315MHZ` (315 MHz)
  - `CC1101_FREQ_434MHZ` (433/434 MHz)
  - `CC1101_FREQ_868MHZ` (868 MHz)
  - `CC1101_FREQ_915MHZ` (915 MHz)
- **Modulation & Preset Data Rates**:
  - `0x01`: GFSK @ 1.2 kbps
  - `0x02`: GFSK @ 38.4 kbps
  - `0x03`: GFSK @ 100 kbps (Default)
  - `0x04`: MSK @ 250 kbps
  - `0x05`: MSK @ 500 kbps
  - `0x06`: OOK @ 4.8 kbps
- **Packet Automation**:
  - Configurable 3-byte header (`length`, `rx_addr`, `tx_addr`).
  - Hardware address filtering: Automatically drops packets not addressed to this node or broadcast (`0x00`).
  - Hardware 16-bit CRC appending and validation.
- **Fast State Transitions**:
  - Work modes: `idle_workmode()`, `receive_workmode()`, `transmit_workmode()`, `fstxon_workmode()`.
- **Diagnostic Signal Metrics**:
  - Real-time RSSI conversion to signed dBm.
  - Link Quality Indication (LQI) and CRC verification status.
- **Transmit Power Ramp Table**: Power amplifier settings from $-30\text{ dBm}$ to $+10\text{ dBm}$.

---

## Hardware & Wiring

```text
Raspberry Pi Pico               TI CC1101 Module
-----------------               ----------------
3V3 (Pin 36)        --------->  VCC (3.0V - 3.6V)
GND (Pin 38)        --------->  GND
GPIO 16 (SPI0 MISO) <---------  MISO / GDO1 / SO
GPIO 17 (SPI0 CSn)  --------->  CSn
GPIO 18 (SPI0 SCK)  --------->  SCK
GPIO 19 (SPI0 MOSI) --------->  MOSI / SI
GPIO 20             <---------  GDO2 (Sync/Packet Available)
GPIO 21             <---------  GDO0 (Optional clock / interrupt)
```

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(CC1101)

target_link_libraries(${PROJECT_NAME} PRIVATE
    CC1101
    HighSPI
    Logger
    MultiCore
    pico_stdlib
    hardware_spi
)
```

---

## API Reference

### Data Structures

```cpp
struct __attribute__((packed)) PacketHeader
{
    uint8_t length;  // Total packet length (header + payload)
    uint8_t rx_addr; // Destination address (0x00 = broadcast)
    uint8_t tx_addr; // Sender address
};

struct __attribute__((packed)) Packet
{
    PacketHeader header;
    uint8_t payload[CC1101_FIFOBUFFER - sizeof(header)];
    std::string to_string() const;
};
```

### Constructor

```cpp
CC1101(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi,
       uint gdo2, uint gdo0, uint8_t freq, uint8_t mode,
       uint8_t channel, uint8_t address);
```

- `spi`: Hardware SPI instance (`spi0` or `spi1`).
- `miso`, `csn`, `sck`, `mosi`: SPI GPIO pin numbers.
- `gdo2`, `gdo0`: CC1101 general digital output pins.
- `freq`: Frequency preset (`CC1101_FREQ_434MHZ`, `CC1101_FREQ_868MHZ`, etc.).
- `mode`: Data rate/modulation preset index (`0x01` through `0x06`).
- `channel`: RF channel index ($0-255$).
- `address`: Node address ($1-255$, or $0$ for promiscuous/broadcast).

### Main Methods

```cpp
void init();
```
Initializes SPI, resets the CC1101, loads register configuration tables, and enters RX mode.

```cpp
bool send_packet(Packet &packet);
```
Sends a packet over the air. Populates `packet.header.tx_addr` with the node's local address.

```cpp
bool packet_available();
```
Checks if an RF packet is ready by testing the GDO2 sync-word detection line.

```cpp
bool get_payload(Packet &packet, int8_t &rssi_dbm, uint8_t &lqi);
```
Reads a received packet from the RX FIFO. Validates hardware CRC and extracts signal strength (`rssi_dbm`) and link quality (`lqi`).

```cpp
void set_output_power_level(int8_t dBm);
```
Selects the nearest matching power level in the PA table ($-30$, $-20$, $-15$, $-10$, $0$, $5$, $7$, $10\text{ dBm}$).

```cpp
void set_myaddr(uint8_t addr);
```
Updates local address filtering register.

---

## Example Usage

### Sender Example

```cpp
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "CC1101.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    CC1101 radio(spi0, 16, 17, 18, 19, 20, 21,
                 CC1101_FREQ_434MHZ, 0x03, 0x00, 0x01); // Local Addr: 0x01
    radio.init();
    radio.set_output_power_level(10); // 10 dBm

    uint32_t counter = 0;
    while (true)
    {
        CC1101::Packet pkt;
        const char *msg = "Hello Pico!";
        uint8_t msg_len = strlen(msg) + 1;

        pkt.header.rx_addr = 0x02; // Destination Node: 0x02
        pkt.header.length = sizeof(CC1101::PacketHeader) + msg_len;
        memcpy(pkt.payload, msg, msg_len);

        if (radio.send_packet(pkt))
        {
            printf("Sent packet #%lu\n", counter++);
        }

        sleep_ms(1000);
    }
}
```

### Receiver Example

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "CC1101.h"

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    CC1101 radio(spi0, 16, 17, 18, 19, 20, 21,
                 CC1101_FREQ_434MHZ, 0x03, 0x00, 0x02); // Local Addr: 0x02
    radio.init();

    printf("Listening for packets...\n");
    while (true)
    {
        if (radio.packet_available())
        {
            CC1101::Packet pkt;
            int8_t rssi;
            uint8_t lqi;

            if (radio.get_payload(pkt, rssi, lqi))
            {
                printf("RX [%02X -> %02X] (%d bytes, RSSI: %d dBm, LQI: %d): %s\n",
                       pkt.header.tx_addr, pkt.header.rx_addr,
                       pkt.header.length, rssi, lqi, (char *)pkt.payload);
            }
        }
        sleep_ms(1);
    }
}
```
