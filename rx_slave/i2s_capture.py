#!/usr/bin/env python3
"""I2S RX Slave Capture - Auto Port Detection"""

import serial
import serial.tools.list_ports
import wave
import struct
import sys
import time

BAUD = 115200
TIMEOUT = 20

print("="*60)
print("I2S RX Slave - Audio Capture")
print("="*60)

# Auto-detect available ports
ports = list(serial.tools.list_ports.comports())
print(f"\nAvailable serial ports:")
for i, port in enumerate(ports):
    print(f"  {i}: {port.device} - {port.description}")

if not ports:
    print("✗ No serial ports found!")
    sys.exit(1)

# Try first available port
PORT = ports[0].device
print(f"\nTrying to connect to: {PORT}")

try:
    ser = serial.Serial(PORT, BAUD, timeout=2)
    time.sleep(1.5)
    print(f"✓ Connected to {PORT} @ {BAUD} baud")
except Exception as e:
    print(f"✗ Connection failed: {e}")
    sys.exit(1)

samples = []
started = False
block_count = 0
start_time = time.time()
last_line_time = time.time()

print("Waiting for Board 2 RX data...")
print("(Press Ctrl+C to stop)\n")

while True:
    elapsed = time.time() - start_time
    
    if elapsed > TIMEOUT and not started:
        print(f"\n✗ Timeout after {TIMEOUT}s - No START marker received")
        print("\nTroubleshooting:")
        print("  1. Check if Board 2 firmware is flashed correctly")
        print("  2. Press RESET button on Board 2")
        print("  3. Try: screen /dev/ttyACM0 115200")
        print("  4. Verify Board 2 is connected to this port")
        break
    
    try:
        line = ser.readline().decode('utf-8', errors='ignore').strip()
        
        if not line:
            # Check if board stopped sending data
            if started and (time.time() - last_line_time) > 5:
                print("\n⚠ Warning: No data for 5 seconds")
                last_line_time = time.time()
            continue
        
        last_line_time = time.time()
        
        # Print all non-data lines for debugging
        if not started:
            print(f"  Board: {line}")
        
        if line == "START":
            print("\n✓ Data stream started!")
            started = True
            continue
        
        if line == "END":
            print(f"\n✓ Stream completed")
            break
        
        if line.startswith("# RX Block"):
            block_count += 1
            print(f"  {line}")
            continue
        
        if line.startswith("ERROR"):
            print(f"\n✗ Board error: {line}")
            break
        
        if line.startswith("✓") or line.startswith("Connections"):
            # Print status messages
            if not started:
                print(f"  Board: {line}")
            continue
        
        if started:
            try:
                val = int(line)
                samples.append(val)
                
                if len(samples) % 1000 == 0:
                    print(f"  Captured: {len(samples)} samples...")
            except ValueError:
                pass  # Ignore non-numeric lines
    
    except KeyboardInterrupt:
        print("\n✗ Interrupted by user")
        break
    except Exception as e:
        print(f"\n✗ Read error: {e}")
        break

ser.close()

print(f"\n" + "="*60)
print("Capture summary:")
print(f"  Total samples: {len(samples)}")
print(f"  RX blocks: {block_count}")
print("="*60)

if len(samples) < 100:
    print(f"\n✗ Insufficient data (need at least 100 samples)")
    print("\nPossible reasons:")
    print("  - Board 2 (RX Slave) not receiving clock signals")
    print("  - Board 1 (TX Master) not started yet")
    print("  - Wire connections incorrect")
    print("  - No common GND between boards")
    sys.exit(1)

# Save WAV
filename = 'loopback_output.wav'

try:
    with wave.open(filename, 'wb') as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(44100)
        
        for s in samples:
            s = max(-32768, min(32767, s))
            w.writeframes(struct.pack('<h', s))
    
    duration_ms = (len(samples) / 2 / 44100) * 1000
    
    print(f"\n✓ SUCCESS - Saved: {filename}")
    print(f"  Duration: {duration_ms:.1f} ms")
    print(f"  File size: {len(samples) * 2} bytes")
    print(f"  Blocks: {block_count}")
    print(f"\nPlay audio:")
    print(f"  aplay {filename}")
    print(f"  vlc {filename}")

except Exception as e:
    print(f"\n✗ Save error: {e}")
    sys.exit(1)

