# ESP32-C6 CAN bus (TWAI) demo

A teaching demo of the ESP32-C6's built-in CAN controller, called **TWAI** (Two-Wire Automotive Interface) by Espressif. Two Seeed Studio XIAO ESP32-C6 boards talk over a CAN bus: one sends a frame every second, the other receives it and prints it on the serial monitor.

![Sender (blue) and receiver (red) connected by a twisted CAN pair](images/can-bus-sender-receiver.jpg)

## Hardware

For each of the two nodes:

- 1 × [Seeed Studio XIAO ESP32-C6](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/)
- 1 × SN65HVD230 CAN transceiver module (3.3 V)
- 1 × mini breadboard and jumper wires

Plus a twisted pair of wires for the bus (CANH / CANL).

The ESP32-C6 has a CAN controller but no transceiver: the SN65HVD230 turns the controller's logic-level TX/RX signals into the differential CANH/CANL signals used on the bus.

## Wiring

![Wiring between the XIAO ESP32-C6 and the SN65HVD230 transceiver](images/can-esp32-schematics.png)

Both nodes are wired the same way:

| XIAO ESP32-C6 | SN65HVD230 |
|---------------|------------|
| 3.3V          | 3V3        |
| GND           | GND        |
| GPIO19        | CTX        |
| GPIO20        | CRX        |

Then connect the two transceivers together: **CANH to CANH** and **CANL to CANL**, using a twisted pair.

A CAN bus needs a 120 Ω termination resistor at each end. Most SN65HVD230 modules already have one on board, so with exactly two nodes no extra resistor is needed.

| Sender (blue breadboard) | Receiver (red breadboard) |
|:---:|:---:|
| ![CAN sender](images/can-sender.jpg) | ![CAN receiver](images/can-receiver.jpg) |

## Software

The repository holds two ESP-IDF projects:

| Project | Role |
|---------|------|
| [`src/esp-idf-can-send`](src/esp-idf-can-send) | Sends a CAN frame every second |
| [`src/esp-idf-can-receive`](src/esp-idf-can-receive) | Receives frames and logs them |

Both use the new ESP-IDF TWAI driver (`esp_twai.h` / `esp_twai_onchip.h`) with these settings:

- Bit rate: **500 kbit/s**, sample point at 75 %
- TX on GPIO19, RX on GPIO20
- On-board LED (GPIO15, active-low) flashes for 100 ms on each frame sent or received

### Sender

Every second, the sender transmits a standard (11-bit ID) data frame:

- **ID:** `0x123`
- **Data (4 bytes):** `01 02 03 nn`, where `nn` is a counter that increments with each frame

```text
I (1234) CAN_TX: CAN Sender ready
I (1244) CAN_TX: Frame sent (ID=0x123, counter=0x00)
I (2344) CAN_TX: Frame sent (ID=0x123, counter=0x01)
```

If no other node acknowledges the frame (receiver unplugged, bus not connected), the transmission fails and a warning is logged. To test a single board without a bus, set `enable_self_test = 1` in the sender's `main.c`.

### Receiver

The receiver handles frames in an interrupt callback, passes them to the main task through a FreeRTOS queue, and logs each one:

```text
I (1234) CAN_RX: CAN receiver active (TX=GPIO19, RX=GPIO20, 500000 bit/s)
I (2244) CAN_RX: Frame received | ID=0x123 (STD) DLC=4 | Data: 01 02 03 00
I (3344) CAN_RX: Frame received | ID=0x123 (STD) DLC=4 | Data: 01 02 03 01
```

The receiver must not be in listen-only mode: in CAN, the receiver acknowledges every frame, and without that acknowledgment the sender reports an error.

## Build and flash

You need [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/latest/esp32c6/get-started/index.html) v6.x, either from the command line or with the ESP-IDF extension for VS Code.

From the command line, for each project:

```bash
cd src/esp-idf-can-send
idf.py set-target esp32c6
idf.py -p /dev/ttyACM0 flash monitor
```

```bash
cd src/esp-idf-can-receive
idf.py set-target esp32c6
idf.py -p /dev/ttyACM1 flash monitor
```

Replace the ports with your own. On Linux, `/dev/ttyACM*` numbers depend on the order the boards are plugged in; `ls /dev/serial/by-id/` gives stable names. Exit the monitor with `Ctrl-]`.

In VS Code, open each project folder in its own window. Both projects are set to flash over UART, using the port in `.vscode/settings.json`.

## License

[MIT](LICENSE)
