"""100 KB serial echo stress test for the earlier UART DMA milestone (commit 75ff8f3).

Note: The final v1 Flight Data Recorder firmware only logs status text over USART2
and does not echo received bytes; check out commit 75ff8f3 to run this test.

Usage (macOS, requires pyserial):
    python3 tools/serial_stress.py
"""
import serial
import glob
import time

port = glob.glob("/dev/tty.usbmodem*")[0]  # macOS ST-LINK Virtual COM port
ser = serial.Serial(port, 115200, timeout=2)
time.sleep(0.5)
ser.reset_input_buffer()

data = b"0123456789ABCDEF" * 6400  # 102,400 bytes (100 KB)
ser.write(data)
ser.flush()

received = bytearray()
deadline = time.time() + 15  # Stop waiting after 15 s if bytes are dropped
while len(received) < len(data) and time.time() < deadline:
    chunk = ser.read(4096)
    if chunk:
        received.extend(chunk)

print(f"Sent: {len(data)} bytes | Received: {len(received)} bytes | Match: {received == data}")
ser.close()
