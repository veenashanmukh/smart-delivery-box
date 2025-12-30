# Smart Delivery Box

This repository contains a simple Python + HTML prototype for a "Smart Delivery Box" project.

Files:
- `design.py` — Python script that uses OpenCV to detect faces and sends status (FACE/NOFACE) to an ESP32 over serial. Requires `opencv-python` and `pyserial`.
- `smart.html` — A tiny web UI to send lock/unlock HTTP requests to an ESP32 running a web server.

Quick start (local):

1. Create a virtual environment:

   ```powershell
   python -m venv .venv
   .\.venv\Scripts\Activate.ps1
   pip install -r requirements.txt
   ```

2. Run the Python script (requires webcam and the ESP32 on correct COM port):

   ```powershell
   python design.py
   ```

Notes:
- Update the serial port in `design.py` (currently `COM7`) if needed.
- `requirements.txt` contains minimal dependencies.

License: Add one if you want to publish this project publicly.
