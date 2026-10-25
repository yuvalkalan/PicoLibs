# AckCC1101

High-performance, connectionless, unsequenced datagram transport layer with automatic acknowledgment checking (UDP-with-ACK) built on top of the CC1101 driver for Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

**AckCC1101** provides ultra-low latency datagram communication over Sub-GHz RF without connection handshakes, sequence stalls, or retransmission delays:

- **Connectionless**: No 3-way handshake (`SYN`/`ACK`) required. Transmit immediately to any target address without establishing a session.
- **Unsequenced Delivery**: Packets are delivered immediately to the application without stream reordering or blocking on out-of-order frames.
- **Single-Packet Transmission (No Retries)**: Packets are transmitted exactly **once with no retries**. Outdated commands are never retransmitted, preventing latency buildup in real-time control applications (e.g. quadcopter flight controls).
- **Acknowledgment Checking**: Even though packets are sent only once, the receiver still generates acknowledgments (ACKs) and the sender still checks and tracks incoming ACKs to verify delivery and monitor link health. If an ACK is not received within the timeout window, the packet is cleared without retransmission.
- **Strict Packet Bounds (No Splitting)**: Packets cannot be fragmented across multiple RF frames. Payloads exceeding the single CC1101 packet limit (`ACK_MAX_PAYLOAD_SIZE = 57` bytes) raise an error (`Error::PAYLOAD_TOO_LARGE`) and are rejected.
- **Multicore Safe**: Protocol background tasks (`update()`) run concurrently on RP2040 Core 1 while the main application logic runs on Core 0, synchronized via recursive mutexes (`ScopedMutexRecursive`).
- **Object-Oriented Inheritance**: Inherits directly from `CC1101`, and its packet header inherits from `CC1101::PacketHeader`.

---

## Comparison: CC1101 vs. AckCC1101 vs. TCPCC1101

| Feature | `CC1101` | `AckCC1101` | `TCPCC1101` |
| :--- | :--- | :--- | :--- |
| **Model** | Raw RF Link Layer | Connectionless Datagram (UDP + ACK) | Connection-Oriented Stream (TCP) |
| **Handshake** | None | None (Connectionless) | 3-Way Handshake (`SYN`/`SYN-ACK`/`ACK`) |
| **Sequencing** | None | Unsequenced | Sequenced & Sorted |
| **Transmissions** | Single-shot | **Single-shot (No retries)** | Multi-attempt automatic retransmission |
| **Acknowledgments** | None | **Automatic per-packet ACK & tracking** | Automatic sequenced ACK |
| **Fragmentation** | None | **None** (Rejects packets > 57 bytes) | Transparent (Up to 1022 bytes payload) |
| **Typical Use** | Broadcast / Low-level | Drones, RC flight, High-rate control loops | Large telemetry, Firmware / Config transfer |

---

## Architecture & Multicore Operation

```text
┌─────────────────────────────────┐       ┌─────────────────────────────────┐
│             Core 0              │       │             Core 1              │
│  User Application Code          │       │  Protocol Engine Loop           │
│                                 │       │                                 │
│  - radio.send(rx_addr, msg)     │       │  while (true) {                 │
│  - radio.receive(msg, timeout)  │       │      radio.update();            │
│  - radio.was_last_packet_acked()│       │  }                              │
│  - radio.is_idle()              │       │                                 │
└────────────────┬────────────────┘       └────────────────┬────────────────┘
                 │                                         │
                 └───────────────┬─────────────────────────┘
                                 │
                     [ ScopedMutexRecursive ]
                                 │
                                 ▼
                     ┌───────────────────────┐
                     │      AckCC1101        │
                     │  Packet Queues, ACKs  │
                     │   CC1101 Hardware SPI │
                     └───────────────────────┘
```

---

## Hardware & Wiring

Identical to `CC1101` wiring requirements:

```text
Raspberry Pi Pico               TI CC1101 Module
-----------------               ----------------
3V3 (Pin 36)        --------->  VCC (3.0V - 3.6V)
GND (Pin 38)        --------->  GND
GPIO 16 (SPI0 MISO) <---------  MISO / GDO1 / SO
GPIO 17 (SPI0 CSn)  --------->  CSn
GPIO 18 (SPI0 SCK)  --------->  SCK
GPIO 19 (SPI0 MOSI) --------->  MOSI / SI
GPIO 20             <---------  GDO2
GPIO 21             <---------  GDO0
```

---

## CMake Integration

Add the library to your `CMakeLists.txt`:

```cmake
add_subdirectory(AckCC1101)

target_link_libraries(${PROJECT_NAME} PRIVATE
    AckCC1101
    CC1101
    HighSPI
    Logger
    MultiCore
    pico_stdlib
    pico_multicore
    pico_rand
    hardware_spi
)
```

---

## API Reference

### Constants & Limits

- `ACK_MAX_PAYLOAD_SIZE`: `57` bytes (maximum user payload capacity in a single CC1101 packet).
- `ACK_CC1101_DEFAULT_TIMEOUT_MS`: `20` ms (default ACK check timeout window).

### Data Structures

```cpp
struct __attribute__((packed)) Msg
{
    uint8_t length = 0;                       // Payload length in bytes (<= 57)
    uint8_t sender_addr = 0;                  // Sender node address
    int8_t rssi = 0;                          // Received signal strength (dBm)
    uint8_t data[ACK_MAX_PAYLOAD_SIZE] = {0}; // Payload data bytes
};

enum class Error : uint8_t
{
    NONE = 0,
    PAYLOAD_TOO_LARGE,      // Attempted to send payload > ACK_MAX_PAYLOAD_SIZE
    INVALID_DESTINATION,    // Destination address is 0x00
    TRANSMIT_FAILED,        // Physical transmission failed
    ACK_TIMEOUT             // No ACK received within timeout window (packet not retried)
};
```

### Constructor

```cpp
AckCC1101(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi,
          uint gdo2, uint gdo0, uint8_t freq, uint8_t mode,
          uint8_t channel, uint8_t address, uint8_t target_address = 0);
```

### Methods

#### Transmission
```cpp
bool send(uint8_t rx_addr, const Msg &msg);
bool send(const Msg &msg);
bool send(uint8_t rx_addr, const void *data, uint8_t length);
bool send(const void *data, uint8_t length);
```
Queues a datagram for single-shot transmission (no retries). Returns `true` on success, or `false` if `length > ACK_MAX_PAYLOAD_SIZE`.

#### Reception
```cpp
bool receive(Msg &msg, uint32_t timeout_ms = 0);
```
Extracts the next received datagram from the RX queue. Automatically sends an ACK back to the transmitter. Returns `true` if available, `false` on timeout.

#### Acknowledgment Checking & Status
```cpp
bool update();                      // Protocol tick function, call in Core 1 loop
bool have_data();                   // Returns true if received datagrams are queued
bool is_idle();                     // Returns true if TX queue is empty and no ACK is pending
bool is_tx_idle();                  // Returns true if physical transmit queue is empty
bool is_ack_pending();              // Returns true if a packet is currently waiting for an ACK
bool was_last_packet_acked() const; // Returns true if the last transmitted packet was acknowledged
uint16_t get_last_acked_id() const; // Returns the ID of the last acknowledged packet
void set_ack_timeout_ms(uint32_t);  // Sets the timeout window for checking ACKs (default 20ms)
uint32_t get_ack_timeout_ms() const;// Returns current ACK timeout window in ms
void clear_rx();                    // Clears received queue
void clear_tx();                    // Clears pending TX queue and awaiting ACK list
void set_target_address(uint8_t a); // Sets default destination address
uint8_t get_target_address() const;
Error get_last_error();             // Returns and clears last error code
bool is_connected();                // Returns true if target address is configured
```

---

## Example Usage

### Sender Node (e.g. Remote Controller)

```cpp
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "AckCC1101.h"

const uint8_t CONTROLLER_ADDR = 0x01;
const uint8_t DRONE_ADDR      = 0x02;

AckCC1101 radio(spi0, 16, 17, 18, 19, 20, 21,
                CC1101_FREQ_434MHZ, 0x03, 0x01, CONTROLLER_ADDR, DRONE_ADDR);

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
    radio.init();
    multicore_launch_core1(core1_worker);

    struct FlightCommand {
        uint16_t throttle;
        int16_t roll;
        int16_t pitch;
        int16_t yaw;
    } cmd = { 250, 0, 0, 0 };

    while (true)
    {
        if (radio.is_idle())
        {
            // Previous packet was acknowledged or cleared (no retries)
            radio.send(&cmd, sizeof(cmd));
        }
        sleep_ms(10);
    }
}
```

### Receiver Node (e.g. Drone)

```cpp
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "AckCC1101.h"

const uint8_t DRONE_ADDR = 0x02;

AckCC1101 radio(spi0, 4, 5, 6, 7, 8, 9,
                CC1101_FREQ_434MHZ, 0x03, 0x01, DRONE_ADDR);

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
    radio.init();
    multicore_launch_core1(core1_worker);

    AckCC1101::Msg msg;
    while (true)
    {
        if (radio.have_data())
        {
            if (radio.receive(msg, 10))
            {
                // Receiver automatically transmitted ACK back to sender
                printf("Received %u bytes from 0x%02X (RSSI: %d dBm)\n",
                       msg.length, msg.sender_addr, msg.rssi);
            }
        }
        sleep_ms(1);
    }
}
```
