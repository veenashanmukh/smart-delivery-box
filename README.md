# Smart Delivery Box

**An IoT parcel box with a Wi-Fi controlled lock. An ESP32 slides the latch with a servo, you lock or unlock it from your phone's browser, and a camera with OpenCV face detection watches whoever is at the box while it's open.**

| The box | The prototype | The phone control page |
|---|---|---|
| ![Servo-driven sliding latch fitted inside the box door](docs/box-servo-latch.jpeg) | ![ESP32 wired on a breadboard](docs/breadboard-esp32.jpeg) | ![Lock and Unlock buttons with live system logs](docs/phone-control-page.jpeg) |

## The problem

Online orders often arrive when nobody is home. That leads to:

- **Parcels left at the door,** where they can be stolen or damaged by rain.
- **Missed deliveries and re-delivery,** wasting time for both the customer and the courier.
- **Handing parcels to neighbours or security,** which isn't always possible or safe.
- **No record of who opened the box,** even when there is a drop box.

## Our solution

**Smart Delivery Box** is a lockable box that the owner controls from a phone:

- **Remote lock and unlock.** The box has its own Wi-Fi network. Open a web page on your phone and press **Unlock** or **Lock**, with no router, internet or app install needed.
- **Physical latch.** A servo motor slides a latch on the door open (90°) and closed (0°).
- **Face check while open.** When the box unlocks, a camera starts OpenCV face detection, so the system knows whether someone is in front of the box while it's open. When the box locks again, the camera stops.
- **Cheap and simple.** One ESP32 board, one servo, and a laptop with a webcam for face detection.

## How a delivery works

1. The courier arrives and the owner (or someone they trust) opens the control page on their phone.
2. They press **Unlock**: the latch slides open and the camera starts watching.
3. The courier places the parcel inside. The system reports **FACE** while someone is at the box, and **NOFACE** when they leave.
4. The owner presses **Lock**: the latch closes and the camera stops.
5. The parcel stays locked in the box until the owner opens it.

## How it works (technical)

```mermaid
flowchart LR
    Phone["📱 Phone / laptop browser"] -- "Wi-Fi: SmartLock_AP<br/>GET /lock · GET /unlock" --> ESP32["ESP32<br/>web server + AP"]
    ESP32 -- "PWM on GPIO 13" --> Servo["Servo<br/>0° locked · 90° unlocked"]
    Servo --> Latch["Sliding latch<br/>on the box door"]
    ESP32 -- "USB serial 115200<br/>UNLOCK / LOCK" --> PC["Laptop: design.py<br/>OpenCV face detection"]
    PC -- "FACE / NOFACE" --> ESP32
```

1. The **ESP32** creates its own Wi-Fi network (`SmartLock_AP`), so the box works anywhere, without a router or internet.
2. You join that network and open **`http://192.168.4.1`**. Pressing **Unlock** sends `GET /unlock`, and the servo turns to 90° to slide the latch open. **Lock** sends `GET /lock` and returns it to 0°.
3. When the box unlocks, the ESP32 also sends `UNLOCK` over USB serial to a laptop running **`design.py`**. That starts the webcam and an **OpenCV face detector**, which reports `FACE` or `NOFACE` back to the ESP32 whenever that changes, so the box knows whether someone is in front of it while it's open. `LOCK` stops the camera.

## Tech stack

| Layer | Technology | Used for |
|---|---|---|
| Microcontroller | **ESP32** (Wi-Fi + Bluetooth SoC) | Access point, HTTP server, servo control, serial link |
| Firmware | **Arduino C++** (Arduino IDE 2.x, esp32 core by Espressif), **ESP32Servo** library | PWM servo control on GPIO 13 |
| Actuator | **SG90 / MG90 servo** | Moves the sliding latch (0° / 90°) |
| Networking | ESP32 **Access Point mode**, plain **HTTP** | Offline control from any browser |
| Computer vision | **Python 3**, **OpenCV** (`opencv-python`), Haar cascade `haarcascade_frontalface_default.xml` | Real-time face detection from the webcam |
| Serial link | **pySerial**, 115200 baud, newline-terminated text commands | Laptop ↔ ESP32 messages |
| Web UI | **HTML + JavaScript** (`fetch`) | Lock / Unlock buttons |
| Build | Breadboard, jumper wires, external 5 V supply | Prototype hardware |

## Serial protocol

Messages are plain text, one per line, at 115200 baud.

| Direction | Message | Meaning |
|---|---|---|
| ESP32 → laptop | `UNLOCK` | Box opened: start face detection |
| ESP32 → laptop | `LOCK` | Box closed: stop face detection |
| Laptop → ESP32 | `FACE` | A face is in front of the camera |
| Laptop → ESP32 | `NOFACE` | No face in view |

The laptop only sends a message when the state changes, so the serial line stays quiet. The ESP32's own log lines start with `# `, so `design.py` ignores them.

## Web endpoints (ESP32)

| Request | What it does | Response |
|---|---|---|
| `GET /` | The phone control page | HTML |
| `GET /unlock` | Servo to 90°, latch opens, sends `UNLOCK` to the laptop | `{"locked":false,"face":"…","clients":1,"uptime":42}` |
| `GET /lock` | Servo to 0°, latch closes, sends `LOCK` to the laptop | `{"locked":true,…}` |
| `GET /status` | Current state; the page checks it every 2 seconds | same JSON |

The page shows the lock state, whether someone is at the box (from the camera), and timestamped system logs.

## Face detection details (`design.py`)

- Reads frames from webcam `0`, mirrors them, and converts them to grayscale.
- Runs OpenCV's `detectMultiScale` with `scaleFactor=1.1`, `minNeighbors=5`, `minSize=(60, 60)`. This is a fast classical detector, so no GPU or model download is needed.
- Draws a box around each face and shows the status in a preview window. Press **Esc** to close it.
- Runs the camera in a background thread while the main thread listens for `UNLOCK` / `LOCK`.
- If the ESP32 isn't plugged in, it runs in **debug mode** and prints what it would have sent.

## Hardware

Full wiring, power notes, board settings and troubleshooting are in **[hardware/WIRING.md](hardware/WIRING.md)**.

| Servo wire | ESP32 pin |
|---|---|
| Red (5 V) | 5V / VIN |
| Brown / Black (GND) | GND |
| Yellow / Orange (signal) | GPIO 13 |

Power the servo from 5 V, never from 3.3 V. Use an external supply if the ESP32 resets when the servo moves.

## Run it

**1. ESP32**

1. Install **Arduino IDE 2.x**, add the board package **esp32 by Espressif Systems**, and install the **ESP32Servo** library (see [hardware/WIRING.md](hardware/WIRING.md)).
2. Open **`firmware/smart_delivery_box/smart_delivery_box.ino`**, choose board **ESP32 Dev Module** and your COM port, and click **Upload**.
3. On your phone, join the Wi-Fi network **`SmartLock_AP`** (password `12345678`) and open **`http://192.168.4.1`**.
4. Press **Unlock** and **Lock**. The Serial Monitor (115200 baud) shows what the box is doing.

**2. Face detection on a laptop** (optional)

```bash
python -m venv .venv
# Windows: .venv\Scripts\activate    macOS/Linux: source .venv/bin/activate
pip install -r requirements.txt
python design.py
```

Change `COM7` in `design.py` to your ESP32's serial port (for example `/dev/ttyUSB0` on Linux).

**3. Standalone control page** (optional)

Open `smart.html` in a browser while connected to `SmartLock_AP`. It sends the same `/lock` and `/unlock` requests.

## Project structure

```
smart-delivery-box/
├── firmware/
│   └── smart_delivery_box/
│       └── smart_delivery_box.ino   # ESP32 code: Wi-Fi AP, web page, servo, serial link
├── design.py           # OpenCV face detection + serial link to the ESP32
├── smart.html          # Minimal Lock / Unlock web page
├── requirements.txt    # opencv-python, pyserial
├── hardware/
│   └── WIRING.md       # Components, pin map, power, Arduino setup, troubleshooting
└── docs/               # Photos of the box, the breadboard and the phone UI
```

## Ideas for next steps

- Unlock only for recognised faces (face recognition rather than detection).
- A one-time PIN for each courier.
- Change the default Wi-Fi password and add authentication to `/unlock`.
- A reed switch to detect when the door is actually closed.

---

Made by **[Veena Shanmukh](https://github.com/veenashanmukh)**.
