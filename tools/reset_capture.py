"""
复位并抓取启动日志（容忍 USB 重新枚举）

用法: python tools/reset_capture.py [COM6] [秒数]
"""
import sys
import time

import serial

port = sys.argv[1] if len(sys.argv) > 1 else "COM6"
secs = float(sys.argv[2]) if len(sys.argv) > 2 else 8.0

buf = bytearray()
resetted = False
end = time.time() + secs

while time.time() < end:
    try:
        ser = serial.Serial(port, 115200, timeout=0.15)
    except Exception:
        time.sleep(0.05)
        continue
    try:
        if not resetted:
            ser.dtr = False
            ser.rts = True
            time.sleep(0.15)
            ser.rts = False
            resetted = True
        while time.time() < end:
            chunk = ser.read(4096)
            if chunk:
                buf += chunk
    except Exception:
        pass          # 设备重枚举：重开端口继续读
    finally:
        try:
            ser.close()
        except Exception:
            pass

text = buf.decode("utf-8", "replace")
lines = [ln.strip() for ln in text.splitlines() if ln.strip()]
print(f"lines: {len(lines)}")
for ln in lines[:40]:
    print(" ", ln[:150])
