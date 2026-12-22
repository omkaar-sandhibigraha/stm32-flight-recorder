import serial
import glob
import time

port = glob.glob("/dev/tty.usbmodem*")[0]
ser = serial.Serial(port, 115200, timeout=2)
time.sleep(0.5)
ser.reset_input_buffer()

data = b"0123456789ABCDEF" * 6400  # 102,400 bytes (100 KB)
ser.write(data)
ser.flush()

received = bytearray()
deadline = time.time() + 15
while len(received) < len(data) and time.time() < deadline:
    chunk = ser.read(4096)
    if chunk:
        received.extend(chunk)

print(f"Sent: {len(data)} bytes | Received: {len(received)} bytes | Match: {received == data}")
ser.close()
