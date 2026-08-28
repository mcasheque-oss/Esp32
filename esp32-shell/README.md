# ESP32-Shell — a lean, layered "hardware shell" firmware

A minimal **boot-to-REPL** firmware for the ESP32 that exposes the chip's
infrastructure at multiple abstraction levels in a single command loop.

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

## Build & run

Requires the Espressif ESP-IDF toolchain (tested against v5.x).

```bash
cd esp32-shell
idf.py set-target esp32        # or esp32s3, esp32c3
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

Then use the serial console:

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
led blink 500
led breath                   # PWM fade via LEDC driver
wait 500                     # pause (script support)
script "led on; wait 700; led off" repeat 3
```

## Safety notes for raw access (`ioreg write`)

Raw register writes can **brick or glitch** the chip (power-domains, straps,
clocks). Treat `ioreg write` as the "chain-of-command" escape hatch:
- Prefer the driver commands (`gpio`, `adc`, `led`) for normal work.
- Read whitelist / bounds-check writes before exposing to a remote agent.
- Only define `SHELL_LED_PIN` for your board (default GPIO2; use 8 on S3/C3).

## Extending: adding a command

1. Add a `cmd_xxx()` to `layers/`,
2. `static const shell_cmd_t s_xxx = { "xxx", "desc", cmd_xxx };`
3. `shell_register(&s_xxx)` in `register_commands()`.
4. Add the `.c` to `main/CMakeLists.txt`.

## Next step: agent / MCP bridge

Each tool is already a plain function behind a tiny fan-out. To let an LLM
agent (e.g. an OpenHands instance) drive the board, expose the same commands
over an MCP server or a `/tools` + `/invoke` HTTP route — that is the
"device exposes infrastructure, LLM decides" pattern this shell is built for.

## Layout

```
main/
  main.c          boot, command table, UART REPL loop, scheduler wiring
  shell/          command registry + dispatch + help
  script/         mini sequence language (layer 3)
  layers/         ioreg / gpio / adc / led command implementations
  sched/          cooperative round-robin task list
CMakeLists.txt    top-level ESP-IDF project
```