# Architecture

```
Tuya AI agent: prompt, voice, Dutch           configured in your Tuya account
        |  Wi-Fi
TuyaOpen v1.10.0: cloud client, pairing, chat components, audio, LVGL
        |
app/                                          character pack (generated C data)
  astro_main   start-up, cloud events  <---  portrait, sounds, texts,
  astro_chat   chat events to states         ring colours, LED expressions
  astro_state  one state for all outputs
  astro_ui / _sound / _power / _auth / _net / _update
  astro_console, _petra, _diag             serial commands and test interfaces
        |  board_com_api.h
boards/taikongren/   pins, latch, LCD, LED face, audio, battery
```

## Rules

1. Pin numbers exist only in `boards/taikongren/taikongren_pins.h`.
2. Character text, colours and images exist only in the character pack.
3. The application reaches the board only through `board_com_api.h` and SDK drivers. A board without an LED
   face returns `OPRT_NOT_SUPPORTED` and the application carries on.
4. Logic that can go wrong without hardware (frames, battery, states, text, PETRA) has no SDK dependency and is
   tested by `scripts/test.sh`.

## States

`astro_state_set()` is the only way to change what the device shows, so screen and LED face always agree.
After a conversation the device returns to the last connection state (idle, offline or pairing).

| State | Shown when | Placeholder expression |
|---|---|---|
| BOOT | Starting | default |
| NO_LICENCE | No product ID or no licence stored | default |
| PAIRING | Waiting for the app | 1 |
| OFFLINE | Cloud connection lost | default |
| IDLE | Ready | default |
| LISTEN, UPLOAD, THINK, SPEAK | During a conversation | 0, 1, 2, 3 |
| LOW_BATTERY | Below 3500 mV, until the next conversation or USB | default |
| AUTO_OFF | Warning before an automatic switch-off | default |
| POWER_OFF | Switching off; final | default |

The SDK drives the ambient light itself: slow blink while listening or thinking, on while speaking.

## Start-up order

1. Power latch, before anything else, because the user is still holding the button.
2. Log, storage, timers, serial commands, licence commands.
3. Pins and drivers. A part that fails is logged and does not stop the others.
4. Chat components, button, test interfaces, start sound.
5. Cloud, only with a product ID and a licence. Otherwise the device stays offline and testable.

## Network

`astro_net` runs in its own task. Each second it finds the first step that fails and logs changes as
`net=<step>`: `unpaired`, `wifi_connecting`, `wifi_no_ap`, `wifi_password`, `wifi_failed`, `dhcp`, `dns`, `cloud`, `agent`, `ready`.
It restarts an unpaired device whose pairing attempt is stuck. It never removes a pairing.

## Serial interfaces

| Port | Rate | Use |
|---|---|---|
| UART0 | 115200 | Licence commands, PETRA or `hw` tests, flashing |
| UART1 (DEBUG pads, probable) | 460800 | Log |
| UART2 | 9600 | LED face |

## Test interfaces

| Switch | Adds | On in |
|---|---|---|
| `CONFIG_ASTRO_HW_TEST` | `hw`, and `talk`, `net`, `unpair` in cloud images | `bringup`, `minimal`, `petra` |
| `CONFIG_ASTRO_PETRA` | [PETRA protocol](petra-protocol.md) | `minimal`, `petra` |
| `CONFIG_ASTRO_TRANSCRIPT_LOG` | Conversation text and full log on UART1 | `minimal`, `petra` |

A switched-off interface is not compiled in, and `scripts/build.sh` rejects an image that still contains it. The licence
commands `auth`, `auth-read` and `auth-reset` are always present, because each device needs its own licence.

PETRA requests, answer text and button presses pass through one queue to one task, so events cannot mix. The protocol
itself is in `astro_petra_core.c`, which is tested on a PC.
