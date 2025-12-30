import cv2
import serial
import time
import threading

# ---------- SERIAL CONNECTION ----------
try:
    esp32 = serial.Serial('COM7', 115200, timeout=1)  # Update COM port if needed
    time.sleep(2)
    print("✅ Connected to ESP32")
except Exception as e:
    esp32 = None
    print(f"⚠️ ESP32 not connected, running in debug mode: {e}")

# ---------- OPENCV FACE DETECTOR ----------
face_cascade = cv2.CascadeClassifier(cv2.data.haarcascades + "haarcascade_frontalface_default.xml")

# ---------- SEND DATA TO ESP32 ----------
def send_to_esp32(command):
    if esp32:
        esp32.write((command + "\n").encode())
        print(f"📤 Sent to ESP32: {command}")
    else:  
        print(f"🧠 (Debug) Would send: {command}")

# ---------- FACE DETECTION LOOP ----------
def face_detection_loop():
    global running
    cap = cv2.VideoCapture(0)
    prev_status = "NOFACE"

    while running and cap.isOpened():
        ret, frame = cap.read()
        if not ret:
            print("Camera not found.")
            break

        frame = cv2.flip(frame, 1)
        gray = cv2.cvtColor(frame, cv2.COLOR_BGR2GRAY)
        faces = face_cascade.detectMultiScale(gray, scaleFactor=1.1, minNeighbors=5, minSize=(60, 60))

        if len(faces) > 0:
            status = "FACE"
            for (x, y, w, h) in faces:
                cv2.rectangle(frame, (x, y), (x + w, y + h), (0, 255, 0), 2)
        else:
            status = "NOFACE"

        cv2.putText(frame, f"Status: {status}", (10, 50),
                    cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 255, 0), 2)

        # Send only when status changes
        if status != prev_status:
            prev_status = status
            send_to_esp32(status)

        cv2.imshow("Face Detection", frame)
        if cv2.waitKey(1) & 0xFF == 27:  # ESC key to exit manually
            running = False
            break

    cap.release()
    cv2.destroyAllWindows()
    print("🔒 Face detection stopped")

# ---------- LISTEN FOR ESP32 COMMANDS ----------
def listen_to_esp32():
    global running
    while True:
        if esp32 and esp32.in_waiting > 0:
            data = esp32.readline().decode().strip().upper()
            if data == "UNLOCK":
                if not running:
                    print("🔓 UNLOCK received — starting face detection")
                    running = True
                    threading.Thread(target=face_detection_loop, daemon=True).start()
            elif data == "LOCK":
                if running:
                    print("🔒 LOCK received — stopping face detection")
                    running = False
        time.sleep(0.1)

# ---------- MAIN ----------
running = False
print("📡 Waiting for commands from ESP32 (UNLOCK / LOCK)...")
listen_to_esp32()

