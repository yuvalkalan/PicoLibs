# ConnectCC1101

Reliable, connection-oriented transport layer (TCP-over-RF) built on top of the CC1101 driver for Raspberry Pi Pico (RP2040 / RP2350).

---

## Overview

While raw Sub-GHz RF is lossy and packet-size limited (64-byte FIFO), **ConnectCC1101** implements a complete TCP-like stateful protocol over the air. It features:
- **3-Way Handshake**: Connection setup (`SYN` $\rightarrow$ `SYN-ACK` $\rightarrow$ `ACK`).
- **Large Message Fragmentation & Reassembly**: Supports messages up to 1022 bytes of payload (`MAX_MSG_SIZE = 1024`), transparently splitting them across multiple RF frames.
- **Reliable In-Order Delivery**: Sequence numbering (`SYN`/`ACK`), selective retransmission, duplicate rejection, and sorting buffer.
- **Multicore Architecture**: Designed to run its protocol engine (`update()`) asynchronously on RP2040 Core 1 while your primary application executes on Core 0.
- **Thread Safety**: All state queues, ACKs, and socket maps are guarded by recursive mutexes (`ScopedMutexRecursive`).
- **Closed-Loop Transmit Power Control**: Adjusts output power dynamically using RSSI metrics reported by the remote peer.

---

## Architecture & Multicore Operation

```text
┌─────────────────────────────────┐       ┌─────────────────────────────────┐
│             Core 0              │       │             Core 1              │
│  User Application Code          │       │  Protocol Engine Loop           │
│                                 │       │                                 │
│  - radio.connect() / accept()   │       │  while (true) {                 │
│  - radio.send(msg)              │       │      radio.update();            │
│  - radio.receive(msg, timeout)  │       │  }                              │
└────────────────┬────────────────┘       └────────────────┬────────────────┘
                 │                                         │
                 └───────────────┬─────────────────────────┘
                                 │
                     [ ScopedMutexRecursive ]
                                 │
                                 ▼
                     ┌───────────────────────┐
                     │   ConnectCC1101       │
                     │   Packet Queues, ACKs │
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
add_subdirectory(ConnectCC1101)

target_link_libraries(${PROJECT_NAME} PRIVATE
    ConnectCC1101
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

### Data Structures

```cpp
struct __attribute__((packed)) Msg
{
    uint16_t length;                                   // Payload length in bytes
    uint8_t data[MAX_MSG_SIZE - sizeof(length)] = {0}; // Payload array (up to 1022 bytes)
};
```

### Constructor

```cpp
ConnectCC1101(spi_inst_t *spi, uint miso, uint csn, uint sck, uint mosi,
              uint gdo2, uint gdo0, uint8_t freq, uint8_t mode,
              uint8_t channel, uint8_t address);
```
Inherits and sets up the underlying CC1101 radio transceiver.

### Connection Management

```cpp
bool connect(uint8_t rx_addr, uint32_t timeout_ms);
```
Initiates a 3-way handshake to connect to remote server node `rx_addr`. Returns `true` if connected.

```cpp
bool accept(uint32_t timeout_ms);
```
Listens as a server for an incoming `SYN` packet and completes the 3-way handshake with the connecting client.

```cpp
void disconnect();
```
Resets connection state, pending ACKs, and transmission queues.

```cpp
bool is_connected();
```
Returns `true` if an active connection is established.

```cpp
bool is_idle();
```
Returns `true` if all outgoing packets have been acknowledged and no incoming packets are queued.

```cpp
bool have_data();
```
Returns `true` if complete or partial incoming data packets have arrived.

### Communication

```cpp
void send(Msg &msg);
```
Slices the message into packet chunks with sequence numbers and adds them to the retransmission queue.

```cpp
bool receive(Msg &msg, uint32_t timeout_ms);
```
Reassembles incoming packet fragments into the complete original message. Returns `true` on successful reconstruction.

```cpp
bool update();
```
Executes protocol state machine processing: checks for received packets, generates ACK packets, and retransmits unacknowledged packets. **Must be called periodically, ideally on Core 1.**

---

## Example Usage

### Server Example

```cpp
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "ConnectCC1101.h"

ConnectCC1101 radio(spi0, 16, 17, 18, 19, 20, 21,
                    CC1101_FREQ_434MHZ, 0x05, 0x00, 0x01); // Server Address: 0x01

void core1_worker()
{
    while (true)
    {
        if (radio.is_connected())
        {
            radio.update();
        }
        sleep_us(100);
    }
}

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    radio.init();
    multicore_launch_core1(core1_worker);

    printf("Waiting for client connection...\n");
    while (true)
    {
        if (radio.accept(5000))
        {
            printf("Client connected!\n");
            while (radio.is_connected())
            {
                if (radio.have_data())
                {
                    ConnectCC1101::Msg msg;
                    if (radio.receive(msg, 3000))
                    {
                        printf("Received (%d bytes): %s\n", msg.length, (char *)msg.data);
                    }
                }
                sleep_ms(1);
            }
            printf("Client disconnected.\n");
        }
    }
}
```

### Client Example

```cpp
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "ConnectCC1101.h"

ConnectCC1101 radio(spi0, 16, 17, 18, 19, 20, 21,
                    CC1101_FREQ_434MHZ, 0x05, 0x00, 0x02); // Client Address: 0x02

void core1_worker()
{
    while (true)
    {
        if (radio.is_connected())
        {
            radio.update();
        }
        sleep_us(100);
    }
}

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    radio.init();
    multicore_launch_core1(core1_worker);

    printf("Connecting to server 0x01...\n");
    while (!radio.connect(0x01, 3000))
    {
        printf("Connection failed, retrying in 1s...\n");
        sleep_ms(1000);
    }
    printf("Connected!\n");

    int counter = 0;
    while (radio.is_connected())
    {
        if (radio.is_idle())
        {
            ConnectCC1101::Msg msg;
            char buffer[128];
            snprintf(buffer, sizeof(buffer), "Telemetry packet #%d", counter++);
            msg.length = strlen(buffer) + 1;
            memcpy(msg.data, buffer, msg.length);

            radio.send(msg);
            sleep_ms(1000);
        }
        sleep_ms(10);
    }
}
```
