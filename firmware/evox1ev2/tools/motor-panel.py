"""Motor panel: --serial COMx for the Arduino sketch, or --elf and --nm for SWD."""
import argparse
import json
import re
import socket
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

parser = argparse.ArgumentParser()
mode = parser.add_mutually_exclusive_group(required=True)
mode.add_argument("--elf")
mode.add_argument("--serial")
parser.add_argument("--nm")
args = parser.parse_args()
if args.serial:
    import serial
    serial_port = None
    ticket = 0
    http_port = 48732
else:
    if not args.nm:
        parser.error("--elf requires --nm")
    symbols = dict((name, int(address, 16)) for address, name in re.findall(
        r"^([0-9a-fA-F]+) [Bb] (panel_\w+)$",
        subprocess.check_output([args.nm, args.elf], text=True), re.M))
    http_port = 48731
lock = threading.Lock()


def exchange(command):
    global serial_port, ticket
    if serial_port is None:
        serial_port = serial.Serial(args.serial, 115200, timeout=.25, write_timeout=1)
    ticket = (ticket + 1) % 1000000000
    try:
        serial_port.write(f"{ticket} {command}\n".encode())
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline:
            fields = serial_port.readline(256).decode(errors="replace").split()
            if len(fields) < 2 or fields[1] != str(ticket):
                continue
            if fields[0] == "ERR":
                raise RuntimeError(" ".join(fields[2:]))
            if fields[0] == "EVO" and len(fields) == 11:
                version, port, duty, *counts = map(int, fields[2:])
                return dict(port=port, duty=abs(duty), reverse=duty<0,
                            counts=counts, version=version)
        raise TimeoutError("ESP32-S3 reply timed out")
    except (OSError, ValueError):
        serial_port.close()
        serial_port = None
        raise


def tcl(command):
    with socket.create_connection(("127.0.0.1", 46731), timeout=1) as sock:
        sock.sendall(command.encode() + b"\x1a")
        data = bytearray()
        while not data.endswith(b"\x1a"):
            chunk = sock.recv(1024)
            if not chunk or len(data) > 4096:
                raise ConnectionError("OpenOCD disconnected")
            data.extend(chunk)
        return data[:-1].decode().strip()


def read(name):
    return int(tcl(f"read_memory {symbols[name]} 32 1"), 0)


def status():
    if args.serial:
        return exchange("status")
    if read("panel_ready") != 0x45564f31:
        raise RuntimeError("SRAM controller is offline")
    active = read("panel_active")
    return dict(port=active & 15, reverse=bool(active & 16), duty=(active >> 8) & 255)


class Handler(BaseHTTPRequestHandler):
    def reply(self, code, payload, mime="application/json"):
        body = payload if isinstance(payload, bytes) else json.dumps(payload).encode()
        self.send_response(code)
        self.send_header("Content-Type", mime)
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/":
            return self.reply(200, Path(__file__).with_suffix(".html").read_bytes(), "text/html; charset=utf-8")
        if self.path != "/status":
            return self.reply(404, {})
        try:
            with lock:
                result = status()
            self.reply(200, result)
        except (OSError, ValueError, RuntimeError) as err:
            self.reply(503, dict(error=str(err)))

    def do_POST(self):
        if (self.path != "/command" or self.headers.get("Host") != f"127.0.0.1:{http_port}"
                or self.headers.get("Origin") != f"http://127.0.0.1:{http_port}"
                or self.headers.get("Content-Type") != "application/json"):
            return self.reply(403, {})
        try:
            length = int(self.headers.get("Content-Length", "0"))
            if not 0 < length <= 256:
                raise ValueError("Invalid command length")
            port, reverse, duty = json.loads(self.rfile.read(length))
            if not (type(port) is int and 0 <= port <= 6 and type(reverse) is bool
                    and type(duty) is int and 1 <= duty <= 100):
                raise ValueError("Invalid motor command")
        except (ValueError, TypeError):
            return self.reply(400, dict(error="Invalid motor command"))
        try:
            with lock:
                if args.serial:
                    op = f"run {port} {-duty if reverse else duty}" if port else "stop"
                    return self.reply(200, exchange(op))
                status()
                seq = ((read("panel_command") >> 24) + 1) & 255
                cmd = (seq << 24) | (duty << 8) | (int(reverse) << 4) | port
                answer = tcl(f"write_memory {symbols['panel_command']} 32 {{{cmd}}}")
                if answer:
                    raise RuntimeError(answer)
                deadline = time.monotonic() + 1
                while read("panel_ack") != cmd:
                    if time.monotonic() >= deadline:
                        raise RuntimeError("Controller did not acknowledge command")
                    time.sleep(0.015)
                result = status()
            self.reply(200, result)
        except (OSError, ValueError, RuntimeError) as err:
            self.reply(503, dict(error=str(err)))


ThreadingHTTPServer(("127.0.0.1", http_port), Handler).serve_forever()
