#!/usr/bin/env python3
"""Read a printer's certificate fingerprint or provision the C3 over USB."""

import argparse
import getpass
import hashlib
import ipaddress
import re
import socket
import ssl
import sys
import time
import warnings


REPLY = re.compile(
    rb"NET (?:STATUS configured=[01] wifi=[01] online=[01] mqtt=[a-z-]+ dropped=\d+"
    rb"|OK (?:saved|offline)|ERR (?:invalid-config|storage|unknown-command))"
)


def printer_ipv4(text):
    try:
        addr = ipaddress.IPv4Address(text)
        if addr.packed[0] in (0, 127) or addr.packed[0] >= 224:
            raise ValueError()
    except ValueError:
        raise argparse.ArgumentTypeError("expected a unicast IPv4 address") from None
    return str(addr)


def pin_argument(text):
    if not re.fullmatch(r"(?:[a-fA-F0-9]{64}|(?:[a-fA-F0-9]{2}:){31}[a-fA-F0-9]{2})", text):
        raise argparse.ArgumentTypeError("expected a 32-byte SHA-256 certificate fingerprint")
    return text.replace(":", "").lower()


def printer_serial(text):
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,32}", text):
        raise argparse.ArgumentTypeError("expected a printer serial of 1–32 ASCII letters/digits/-/_")
    return text


def exact_leaf(ip):
    # Enrollment probe only. No MQTT application data or credentials are sent.
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    ctx.check_hostname = False
    ctx.verify_mode = ssl.CERT_NONE
    ctx.minimum_version = ssl.TLSVersion.TLSv1_2
    with socket.create_connection((ip, 8883), timeout=5) as conn:
        with ctx.wrap_socket(conn) as tls:
            cert = tls.getpeercert(binary_form=True)
    if not cert:
        raise OSError("peer sent no certificate")
    return hashlib.sha256(cert).hexdigest()


def hidden_bytes(prompt, low, high):
    # getpass normally falls back to echoing input if there's no terminal.
    # Fail closed instead; never allow passwords on argv or via that fallback.
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        value = getpass.getpass(prompt).encode("utf-8")
    if not low <= len(value) <= high or b"\x00" in value:
        raise ValueError("input length/content outside the allowed byte range")
    return value.hex() or "-"


def send(port, line):
    # USB Serial/JTAG RX on Arduino 2.x defaults to 256 bytes. Do not send
    # the whole max-length SET line as one burst; no terminal echo or history.
    wire = b"\n" + line.encode("ascii") + b"\n"
    for i in range(0, len(wire), 48):
        port.write(wire[i:i + 48])
        port.flush()
        time.sleep(0.02)


def receive(port, accept, timeout=16):
    deadline = time.monotonic() + timeout
    partial = b""
    while time.monotonic() < deadline:
        partial += port.read_until(size=512)
        if partial.endswith(b"\n"):
            line, partial = partial.rstrip(b"\r\n"), b""
            if REPLY.fullmatch(line) and line.startswith(accept):
                return line.decode("ascii")
        elif len(partial) > 1024:
            partial = b""
    raise TimeoutError("no matching C3 reply; check USB port, close the serial monitor, and query status")


def provision(args):
    # Only the USB commands need pyserial; fingerprint is stdlib-only.
    try:
        import serial
    except ImportError:
        raise RuntimeError("install pyserial: python -m pip install pyserial") from None
    with serial.Serial(args.port, 115200, timeout=0.25, write_timeout=2) as port:
        time.sleep(0.5)
        port.reset_input_buffer()
        send(port, "NET STATUS")
        reply = receive(port, b"NET STATUS ")
        if args.action == "status":
            print(reply)
            return 0
        if args.action == "offline":
            line = "NET OFF"
        else:
            ssid = hidden_bytes("Wi-Fi SSID (hidden): ", 1, 32)
            password = hidden_bytes("Wi-Fi password (blank for open Wi-Fi): ", 0, 64)
            access = hidden_bytes("Printer LAN access code: ", 1, 64)
            line = f"NET SET {ssid} {password} {args.printer} {args.serial} {access} {args.pin}"
        send(port, line)
        reply = receive(port, (b"NET OK ", b"NET ERR "))
        print(reply)
        if not reply.startswith("NET OK "):
            return 1
        send(port, "NET STATUS")
        print(receive(port, b"NET STATUS "))
        return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest="action", required=True)
    probe = actions.add_parser("fingerprint", help="read an unverified leaf fingerprint; no credentials sent")
    probe.add_argument("--printer", type=printer_ipv4, required=True)
    for action in ("set", "status", "offline"):
        sub = actions.add_parser(action)
        sub.add_argument("--port", required=True, help="e.g. /dev/ttyACM0 or COM7")
        if action == "set":
            sub.add_argument("--printer", type=printer_ipv4, required=True)
            sub.add_argument("--serial", type=printer_serial, required=True)
            sub.add_argument("--pin", type=pin_argument, required=True, help="verified exact leaf SHA-256")
    args = parser.parse_args()
    try:
        if args.action == "fingerprint":
            print("Unverified observation: confirm the source on an isolated LAN or via trusted evidence.",
                  file=sys.stderr)
            print(exact_leaf(args.printer))
            return 0
        return provision(args)
    except (OSError, ValueError, EOFError, RuntimeError, getpass.GetPassWarning) as exc:
        print(f"Provisioning error: {exc}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("Cancelled", file=sys.stderr)
        return 130


if __name__ == "__main__":
    sys.exit(main())
