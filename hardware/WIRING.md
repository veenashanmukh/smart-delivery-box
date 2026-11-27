# Wiring and ESP32 setup

The ESP32 drives an SG90-class servo that slides the box's latch. It runs as a Wi-Fi access point, so no router is needed.

## Components

| Component | Qty |
|---|---|
| ESP32 dev board (Wi-Fi built in) | 1 |
| Servo motor (SG90 / MG90 or similar) | 1 |
| Jumper wires | as needed |
| External 5 V supply (recommended) | 1 |
| Phone or laptop | 1 |

## Servo → ESP32

| Servo wire | Function | ESP32 pin |
|---|---|---|
| Red | VCC (5 V) | 5V / VIN |
| Brown / Black | GND | GND |
| Yellow / Orange / White | Signal (PWM) | GPIO 13 |

**Power notes**

- Don't power the servo from the ESP32's 3.3 V pin.
- If the servo jitters or the ESP32 resets, use an external 5 V supply.
- Always connect the external supply's GND to the ESP32's GND.

## Servo positions

| State | Angle |
|---|---|
| Locked | 0° |
| Unlocked | 90° |

## Network

| Setting | Value |
|---|---|
| Mode | Access Point (AP) |
| SSID | `SmartLock_AP` |
| Password | `12345678` (change this before real use) |
| ESP32 address | `http://192.168.4.1` |

## HTTP endpoints

| Request | Effect |
|---|---|
| `GET /unlock` | Servo to 90°, latch opens |
| `GET /lock` | Servo to 0°, latch closes |
| `GET /status` | Current lock and face state as JSON |

The firmware is in [`firmware/smart_delivery_box/smart_delivery_box.ino`](../firmware/smart_delivery_box/smart_delivery_box.ino).

## Arduino IDE setup

1. Install Arduino IDE 2.x.
2. Boards Manager: install **esp32 by Espressif Systems**.
3. Library Manager: install **ESP32Servo** (Kevin Harrington).

| Board setting | Value |
|---|---|
| Board | ESP32 Dev Module |
| Upload speed | 921600 |
| CPU frequency | 240 MHz |
| Flash mode | DIO |
| Port | the ESP32's COM port |

Open the Serial Monitor at **115200 baud** to see logs.

## Troubleshooting

| Problem | Fix |
|---|---|
| Servo doesn't move | Check GPIO 13 and the 5 V power |
| ESP32 keeps restarting | Power the servo from an external 5 V supply |
| Page doesn't load | Join `SmartLock_AP` first, then open `192.168.4.1` |
| Garbled text in Serial Monitor | Set the baud rate to 115200 |
