# ESP32-Shell — a lean, layered "hardware shell" firmware

A minimal **boot-to-REPL** firmware for the ESP32 that exposes the chip's
infrastructure at multiple abstraction levels in a single command loop —
with an optional **MCP bridge** so an LLM agent can drive the board as tools.

```
Layer 3  script        scripted command sequences (mini language)
Layer 2  led / named   semantic actions on top of drivers
Layer 1  gpio, adc     peripheral driver abstraction
Layer 0  ioreg         raw memory-mapped register read/write
                       | boots straight into the shell
                       | cooperative scheduler ticks background tasks
ESP32 (ESP-IDF + FreeRTOS underneath)
```

## The design decision: lean shell, not a kernel

This is deliberately a *monolithic application*, not an OS kernel.

- A kernel exists to *isolate* independent programs from each other (memory
  spaces, syscall layers). That isolation is exactly what would fight the
  whole point of raw register access.
- We want to sit *next to* the hardware, not behind an abstraction wall.
  So structure comes from **code layering** (functions/files/L0-L3), not from
  OS processes.
- Background work is handled by a ~40-line **cooperative scheduler**
  (`sched.c`): a flat list of callbacks, pure round-robin time-sliced in the
  main loop. No MMU, no virtual memory, no context-switch overhead.

If you later want *real* multitasking, ESP-IDF already gives you FreeRTOS
underneath — use a firmware task (ringbuffer + command queue) rather than
rearchitecting a kernel.

---

## Flashing WITHOUT MCP (plain serial shell)

### 1. Install ESP-IDF (once)

Requires the Espressif ESP-IDF toolchain (v5.x). On Linux/macOS:

```bash
mkdir -p ~/esp
cd ~/esp
git clone --recursive -b v5.3.2 https://github.com/espressif/esp-idf.git
cd esp-idf
./install.sh esp32            # only the esp32 target you need
. ./export.sh                 # adds idf.py to PATH (run in each new shell)
```

Windows: use the [ESP-IDF PowerShell installer](https://docs.espressif.com/projects/esp-idf/en/v5.3.2/esp32/get-started/windows-setup.html).

> Tip: a Docker image (`espressif/idf:v5.3.2`) also works:
> `docker run --rm -it -v $PWD:/project -w /project espressif/idf:v5.3.2 idf.py build`

### 2. Build & flash

```bash
cd esp32-shell
idf.py set-target esp32        # or esp32s3, esp32c3
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

- On Linux add your user to the `dialout` or `uucp` group for `/dev/ttyUSB0` access.
- Windows/macOS use the correct COM port / `/dev/cu.*` device.
- `monitor` opens the serial console. Exit with `Ctrl-]`.

### 3. Use the shell

```
help                         # list commands
ioreg info                   # known peripheral base addresses
ioreg read GPIO:4            # raw read of GPIO register offset 4
ioreg write GPIO:4 0x100     # raw write (unguarded — be careful)
gpio mode 2 out
gpio set 2 HIGH
gpio get 2
adc read 34                  # sample pin 34 -> millivolts
led on / led off
led blink 500                # every 500 ms
led blink 500 5              # bounded: blink 5 times (safe for agents)
led breath                   # PWM fade via LEDC driver
led breath 2                 # bounded: 2 fade cycles
wait 500                     # pause (script support)
script "led on; wait 700; led off" repeat 3
```

Output lines are followed by a `esp32> ` prompt, which is how the MCP bridge
detects that a command finished.

---

## Flashing WITH MCP (LLM agent drives the board)

Same firmware — the MCP layer runs on the **host**, not the ESP32. The chip
just exposes its UART shell; a Python bridge translates that into [Model
Context Protocol](https://modelcontextprotocol.io) tools for the agent.

### 0. Requirements

- A computer with Python 3.10+ and a serial connection to the flashed ESP32.
- The firmware flashed as above (the MCP bridge needs the `esp32> ` prompt;
  no firmware changes required).

### 1. Install the bridge

```bash
cd esp32-shell/mcp_bridge
python3 -m venv .venv && source .venv/bin/activate   # optional but recommended
pip install -r requirements.txt
```

### 2. Test the bridge directly (no agent yet)

```bash
python server.py --port /dev/ttyUSB0 --baud 115200
```

Leave it running; it speaks MCP/stdio on stdin/stdout, so you can also pipe
JSON-RPC requests to it manually. If bridging fails, confirm the firmware
`monitor` still works (only one process may own the serial port).

> Windows note: python `server.py --port COM3`.

### 3. Let an agent use it

**Claude Desktop / Claude Code** — add to your MCP config
(`claude_desktop_config.json` or `claude mcp add`):

```json
{
  "mcpServers": {
    "esp32-shell": {
      "command": "python",
      "args": ["/absolute/path/to/esp32-shell/mcp_bridge/server.py", "--port", "/dev/ttyUSB0"]
    }
  }
}
```

**OpenHands** — add the bridge as an MCP server (see OpenHands MCP config docs).
Point the tool at `python .../server.py --port /dev/ttyUSB0`; whichever entry
point your OpenHands install uses (CLI/Agent SDK/local config), register it
with `mcpServers` exactly as above.

> If you run the bridge with `mcp.run()`, it uses the **stdio transport** — the
> most portable option for local agents. For remote agents, run it over SSE/HTTP
> and give the agent the endpoint URL.

### 4. Exposed tools

Exposed by `server.py`:

| MCP tool        | Firmware command                    | Layer |
|-----------------|-------------------------------------|-------|
| `gpio_set`      | `gpio set <pin> <HIGH/LOW>`         | 1     |
| `gpio_get`      | `gpio get <pin>`                    | 1     |
| `adc_read`      | `adc read <pin>`                    | 1     |
| `led_control`   | `led on/off/blink/breath`           | 2     |
| `ioreg_read`    | `ioreg read <addr\|NAME:off>`       | 0     |
| `script`        | `script "<a; b; ...>" [repeat N]`   | 3     |

`ioreg_read` is read-only; for **write** access add a whitelisted
`ioreg write` tool on the host (see safety notes).

---

## Safety notes for raw access (`ioreg write`)

Raw register writes can **brick or glitch** the chip (power-domains, straps,
clocks). Treat `ioreg write` as the "chain-of-command" escape hatch:

- Prefer the driver commands (`gpio`, `adc`, `led`) for normal work.
- Whitelist / bounds-check writes before exposing to a remote agent (the MCP
  bridge currently exposes read-only `ioreg`).
- Only define `SHELL_LED_PIN` for your board (default GPIO2; use 8 on S3/C3).
- `led blink`/`led breath` accept a count to stop automatically — important
  when a remote agent has no physical access to press `^C`.

## Extending: adding a command

1. Add a `cmd_xxx()` to `layers/`,
2. `static const shell_cmd_t s_xxx = { "xxx", "desc", cmd_xxx };`
3. `shell_register(&s_xxx)` in `register_commands()`.
4. Add the `.c` to `main/CMakeLists.txt`.

## Layout

```
esp32-shell/
  main/
    main.c          boot, command table, UART REPL loop, scheduler wiring
    shell/          command registry + dispatch + help
    script/         mini sequence language (layer 3)
    layers/         ioreg / gpio / adc / led command implementations
    sched/          cooperative round-robin task list
  mcp_bridge/
    server.py       MCP (stdio) server exposing shell commands as tools
    requirements.txt
  CMakeLists.txt    top-level ESP-IDF project
```