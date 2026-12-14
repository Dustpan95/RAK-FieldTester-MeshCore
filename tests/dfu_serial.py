"""Check the RUI host tool's serial transfers on a fresh Linux PTY only.

This receiver implements the successful Nordic serial DFU exchange. It does
not model bootloader entry, signatures, flash, reboot or a physical device.
"""
import json
import os
import select
import struct
import subprocess
import sys
import time
import tty
import zipfile
import zlib
from pathlib import Path


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def transfer(tool, package):
    with zipfile.ZipFile(package) as archive:
        app = json.loads(archive.read("manifest.json"))["manifest"]["application"]
        expected = {1: archive.read(app["dat_file"]), 2: archive.read(app["bin_file"])}
    master, slave = os.openpty()
    try:
        tty.setraw(slave)
        # Never take a port name from the environment or caller.
        args = [tool, "dfu", "serial", "--package", package, "-p", os.ttyname(slave),
                "-b", "115200", "-cd", "0", "-t", "2", "-prn", "0"]
        with subprocess.Popen(args, stdout=subprocess.DEVNULL) as process:
            try:
                receive(master, process, expected)
            finally:
                if process.poll() is None:
                    process.kill()
    finally:
        os.close(master)
        os.close(slave)
    print(f"{Path(package).name}: simulated serial transfer matched init and {len(expected[2])} app bytes")


def receive(master, process, expected):
    limits = {1: 512, 2: 4096}
    data = {1: bytearray(), 2: bytearray()}
    kind = 0
    end = None
    buffer = b""
    deadline = time.monotonic() + 45
    while process.poll() is None:
        require(time.monotonic() < deadline, "serial mock timed out")
        if not select.select([master], [], [], 0.1)[0]:
            continue
        buffer += os.read(master, 8192)
        while b"\xc0" in buffer:
            frame, buffer = buffer.split(b"\xc0", 1)
            if not frame:
                continue
            frame = frame.replace(b"\xdb\xdc", b"\xc0").replace(b"\xdb\xdd", b"\xdb")
            op, payload = frame[0], frame[1:]
            result = b""
            if op == 9:  # Ping
                result = payload
            elif op == 2:  # Disable packet receipt notifications
                require(payload == b"\x00\x00", "unsupported PRN")
            elif op == 7:  # Serial MTU
                result = struct.pack("<H", 512)
            elif op == 6:  # Select init packet or firmware
                require(end is None and payload == bytes([kind + 1]), "unexpected selection")
                if kind:
                    require(data[kind] == expected[kind], "incomplete init packet")
                kind = payload[0]
                result = struct.pack("<III", limits[kind], 0, 0)
            elif op == 1:  # Create object
                target, size = struct.unpack("<BI", payload)
                require(target == kind and end is None and 0 < size <= limits[kind], "invalid object")
                end = len(data[kind]) + size
                require(end <= len(expected[kind]), "oversized transfer")
            elif op == 8:  # Write
                require(end is not None and len(data[kind]) + len(payload) <= end, "excess data")
                data[kind].extend(payload)
                continue
            elif op == 3:  # Cumulative offset and CRC
                result = struct.pack("<II", len(data[kind]), zlib.crc32(data[kind]))
            elif op == 4:  # Execute
                require(end == len(data[kind]), "incomplete object")
                end = None
            else:
                raise ValueError(f"unexpected DFU opcode {op}")
            reply = bytes([0x60, op, 1]) + result
            os.write(master, reply.replace(b"\xdb", b"\xdb\xdd").replace(b"\xc0", b"\xdb\xdc") + b"\xc0")
    require(process.returncode == 0, f"nrfutil failed with exit {process.returncode}")
    require(end is None and data == expected, "serial data differs from package")


if __name__ == "__main__":
    _, executable, candidate, factory = sys.argv
    for path in (candidate, factory):
        transfer(executable, path)
