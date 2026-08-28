#!/usr/bin/env python3
"""MCP bridge: expose the ESP32-Shell firmware as Model Context Protocol tools.

The firmware runs a tiny UART shell (`esp32> ` prompt). This server connects to
that serial port and advertises each shell command as an MCP tool, so an LLM
agent (Claude Desktop, OpenHands, Cline, ...) can drive the board remotely.

Run:
    pip install -r requirements.txt
    python server.py --port /dev/ttyUSB0 [--baud 115200]

Then register `python /path/to/server.py --port /dev/ttyUSB0` as an MCP stdio
server in your agent's configuration (see README for OpenHands/Claude config).
"""

from __future__ import annotations

import argparse
import time

import serial
from mcp.server.fastmcp import FastMCP

PROMPT = "esp32> "

# command name -> (description, {arg: (type, help, [optional])})
TOOLS: dict[str, tuple[str, dict]] = {
    "gpio_set": (
        "Set a GPIO pin HIGH or LOW (Level 1 driver).",
        {
            "pin": ("int", "GPIO number 0-39"),
            "level": ("str", "HIGH or LOW"),
        },
    ),
    "gpio_get": (
        "Read the current level of a GPIO pin (Level 1 driver).",
        {"pin": ("int", "GPIO number 0-39")},
    ),
    "adc_read": (
        "Sample an analog pin and return millivolts (Level 1 driver).",
        {"pin": ("int", "Pin with ADC1, typically 32-39")},
    ),
    "led_control": (
        "High-level LED action: on, off, blink <ms> [count], breath [cycles].",
        {
            "action": ("str", "on | off | blink | breath"),
            "arg1": ("int", "blink: period ms; breath: cycles", True),
            "arg2": ("int", "blink: blink count", True),
        },
    ),
    "ioreg_read": (
        "Raw memory-mapped register read (Level 0).",
        {"address_or_name": ("str", "hex addr or NAME[:offset], e.g. GPIO:4")},
    ),
    "script": (
        'Run a scripted sequence: "cmd; cmd; ..." optionally "repeat N".',
        {
            "sequence": ("str", "semicolon-separated commands"),
            "repeat": ("int", "repeat count", True),
        },
    ),
}


class ESP32Shell:
    """Talks to the firmware's UART shell."""

    def __init__(self, port: str, baud: int, timeout: float = 0.5):
        self.ser = serial.Serial(port, baud, timeout=timeout)
        time.sleep(1.0)  # let the console/UART driver settle
        self.ser.reset_input_buffer()

    def _read_until_prompt(self, limit_s: float = 5.0, command: str = "") -> str:
        out = b""
        deadline = time.time() + limit_s
        while time.time() < deadline:
            chunk = self.ser.read(256)
            if not chunk:
                continue
            out += chunk
            if PROMPT.encode() in out:
                break
        text = out.decode(errors="replace")

        # Strip everything from the first prompt onward. The output layout is:
        #   <echoed command>\r\n<result lines>\r\nesp32>
        idx = text.find(PROMPT)
        if idx >= 0:
            text = text[:idx]
        lines = [ln.strip() for ln in text.splitlines() if ln.strip()]

        # Drop the echoed command line if present (USB-UART loopback echo).
        if lines and lines[0] == command.strip():
            lines = lines[1:]

        return "\n".join(lines)

    def run(self, command: str) -> str:
        self.ser.write((command + "\n").encode())
        return self._read_until_prompt(command=command)

    def close(self) -> None:
        self.ser.close()


_shell: ESP32Shell | None = None


def get_shell() -> ESP32Shell:
    if _shell is None:
        raise RuntimeError("--port not provided on the command line")
    return _shell


def run(cmd: str) -> dict:
    """Execute a firmware command and return a clean result dict."""
    try:
        shell = get_shell()
    except RuntimeError as exc:
        return {"error": str(exc)}
    try:
        return {"output": shell.run(cmd)}
    except Exception as exc:
        return {"error": str(exc)}


def main() -> None:
    parser = argparse.ArgumentParser(description="MCP bridge to ESP32-Shell firmware")
    parser.add_argument("--port", default="/dev/ttyUSB0", help="serial device (e.g. /dev/ttyUSB0 on Linux, COM3 on Windows)")
    parser.add_argument("--baud", type=int, default=115200, help="serial baud rate")
    args = parser.parse_args()

    global _shell
    _shell = ESP32Shell(args.port, args.baud)

    mcp = FastMCP("esp32-shell")

    @mcp.tool(description=TOOLS["gpio_set"][0])
    def gpio_set(pin: int, level: str) -> dict:
        """Set a GPIO pin HIGH or LOW."""
        return run(f"gpio set {pin} {level}")

    @mcp.tool(description=TOOLS["gpio_get"][0])
    def gpio_get(pin: int) -> dict:
        """Read the current level of a GPIO pin."""
        return run(f"gpio get {pin}")

    @mcp.tool(description=TOOLS["adc_read"][0])
    def adc_read(pin: int) -> dict:
        """Sample an analog pin and return millivolts."""
        return run(f"adc read {pin}")

    @mcp.tool(description=TOOLS["led_control"][0])
    def led_control(action: str, arg1: int | None = None, arg2: int | None = None) -> dict:
        """High-level LED action: on, off, blink <ms> [count], breath [cycles]."""
        parts = ["led", action]
        if arg1 is not None:
            parts.append(str(arg1))
        if arg2 is not None:
            parts.append(str(arg2))
        return run(" ".join(parts))

    @mcp.tool(description=TOOLS["ioreg_read"][0])
    def ioreg_read(address_or_name: str) -> dict:
        """Raw memory-mapped register read (Level 0)."""
        return run(f"ioreg read {address_or_name}")

    @mcp.tool(description=TOOLS["script"][0])
    def script(sequence: str, repeat: int | None = None) -> dict:
        """Run a scripted sequence of semicolon-separated commands."""
        cmd = f"script {sequence}"
        if repeat:
            cmd += f" repeat {repeat}"
        return run(cmd)

    mcp.run()  # stdio transport


if __name__ == "__main__":
    main()