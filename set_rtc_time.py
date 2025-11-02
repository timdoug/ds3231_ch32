#!/usr/bin/env python3
"""
Set DS3231 RTC time from local machine via serial connection.
Automatically detects the serial port and sets the current time/date.
"""

import serial
import serial.tools.list_ports
import time
from datetime import datetime, timedelta
import sys
import argparse

def find_ch32_port():
    """Find the CH32V003 serial port automatically."""
    ports = serial.tools.list_ports.comports()

    # Common CH32/WCH Link device identifiers
    ch32_identifiers = ['1a86:8010', 'WCH', 'CH32', 'USB Serial', '/dev/tty.usbserial', '/dev/ttyUSB', '/dev/ttyACM']

    for port in ports:
        port_str = str(port).lower()
        device_str = port.device.lower()

        # Check various identifiers
        for identifier in ch32_identifiers:
            if identifier.lower() in port_str or identifier.lower() in device_str:
                return port.device

        # Also check VID:PID
        if hasattr(port, 'vid') and hasattr(port, 'pid'):
            if port.vid == 0x1a86:  # WCH vendor ID
                return port.device

    # If not found, list available ports for manual selection
    if ports:
        print("Available serial ports:")
        for i, port in enumerate(ports):
            print(f"  {i}: {port.device} - {port.description}")

        try:
            choice = int(input("Select port number: "))
            if 0 <= choice < len(ports):
                return ports[choice].device
        except (ValueError, IndexError):
            pass

    return None

def wait_for_prompt(ser, prompt="Select option: ", timeout=2):
    """Wait for the menu prompt."""
    ser.timeout = timeout
    buffer = b""
    start_time = time.time()

    while time.time() - start_time < timeout:
        if ser.in_waiting:
            chunk = ser.read(ser.in_waiting)
            buffer += chunk
            if prompt.encode() in buffer:
                return True
    return False

def send_command(ser, command, wait_time=0.1):
    """Send a command and wait briefly."""
    ser.write(command.encode())
    time.sleep(wait_time)
    # Clear any response
    if ser.in_waiting:
        ser.read(ser.in_waiting)

def set_rtc_time(port, baud_rate=115200, timezone_offset=None, compensation_ms=1050):
    """Set the RTC time via serial connection.

    Args:
        port: Serial port path
        baud_rate: Communication speed (default 115200)
        timezone_offset: Hours offset from local time
        compensation_ms: Milliseconds to add for serial/processing delay (default 1050)
    """

    try:
        print(f"Connecting to {port} at {baud_rate} baud...")
        ser = serial.Serial(port, baud_rate, timeout=1)
        time.sleep(2)  # Wait for device to initialize

        # Clear any pending data
        ser.reset_input_buffer()
        ser.reset_output_buffer()

        # Send 'h' to get menu first
        ser.write(b'h')
        time.sleep(0.5)

        # Read and display initial response
        if ser.in_waiting:
            response = ser.read(ser.in_waiting).decode('utf-8', errors='ignore')
            print("Device response:")
            print(response)

        # Clear buffer again
        ser.reset_input_buffer()

        # Prepare for setting time - get menu ready first
        time.sleep(0.5)
        ser.write(b'2')  # Select "Set time" option
        time.sleep(0.3)  # Reduced delay

        # Wait for next second boundary for precise timing
        print("\nSynchronizing to next second...")
        start_us = datetime.now().microsecond
        if start_us > 100000:  # If we're past 0.1 seconds, wait for next second
            time.sleep((1000000 - start_us) / 1000000.0)

        # Capture time right before sending, with small compensation for serial delay
        # Add compensation for serial transmission and processing time
        now = datetime.now() + timedelta(milliseconds=compensation_ms)
        if timezone_offset:
            now = now + timedelta(hours=timezone_offset)

        # Send time immediately
        time_str = now.strftime("%H:%M:%S")
        print(f"Setting time to: {now.strftime('%Y-%m-%d %H:%M:%S')}")
        print(f"  Sending: {time_str}")
        ser.write(time_str.encode())
        ser.write(b'\r')
        time.sleep(0.3)  # Reduced delay

        # Read response
        response = ser.read(1000).decode('utf-8', errors='ignore')
        if "successfully" in response.lower():
            print("  ✓ Time set successfully")
        elif response:
            print(f"  Response: {response.strip()}")

        # Wait for next prompt
        time.sleep(0.3)  # Reduced delay

        # Set date
        print("Setting date...")
        ser.write(b'3')  # Select "Set date" option
        time.sleep(0.3)  # Reduced delay

        # Send date in YYYY-MM-DD format
        date_str = now.strftime("%Y-%m-%d")
        print(f"  Sending: {date_str}")
        ser.write(date_str.encode())
        ser.write(b'\r')
        time.sleep(0.3)  # Reduced delay

        # Read response
        response = ser.read(1000).decode('utf-8', errors='ignore')
        if "successfully" in response.lower():
            print("  ✓ Date set successfully")
        elif response:
            print(f"  Response: {response.strip()}")

        # Verify by reading back
        print("\nVerifying RTC time...")
        time.sleep(0.5)
        ser.write(b'1')  # Select "Read time/date" option
        time.sleep(0.5)

        if ser.in_waiting:
            response = ser.read(ser.in_waiting).decode('utf-8', errors='ignore')
            lines = response.strip().split('\n')
            for line in lines:
                if 'Time:' in line or 'Date:' in line:
                    print(f"  RTC reports: {line.strip()}")

        print("\n✓ RTC time synchronization complete!")

        # Optional: Set aging offset to 0 for initial calibration
        # Skip interactive prompt to avoid EOF errors in non-interactive mode

        ser.close()
        return True

    except serial.SerialException as e:
        print(f"Serial error: {e}")
        return False
    except KeyboardInterrupt:
        print("\nInterrupted by user")
        return False
    except Exception as e:
        print(f"Error: {e}")
        return False

def main():
    parser = argparse.ArgumentParser(description='Set DS3231 RTC time from local machine')
    parser.add_argument('-p', '--port', help='Serial port (auto-detect if not specified)')
    parser.add_argument('-b', '--baud', type=int, default=115200, help='Baud rate (default: 115200)')
    parser.add_argument('-t', '--timezone', type=float, help='Timezone offset in hours (e.g., -5 for EST)')
    parser.add_argument('-c', '--compensation', type=int, default=1050,
                        help='Compensation in milliseconds for serial delay (default: 1050, use 0 for no compensation)')

    args = parser.parse_args()

    # Find serial port
    port = args.port
    if not port:
        print("Auto-detecting CH32V003 serial port...")
        port = find_ch32_port()

        if not port:
            print("Error: Could not find CH32V003 device.")
            print("Please specify the port with -p option")
            sys.exit(1)

    print(f"Using port: {port}")

    # Set the RTC time
    print(f"Using {args.compensation}ms compensation for serial delay")
    if set_rtc_time(port, args.baud, args.timezone, args.compensation):
        sys.exit(0)
    else:
        sys.exit(1)

if __name__ == "__main__":
    main()