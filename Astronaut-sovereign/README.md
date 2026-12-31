# Astronaut-sovereign

> [!WARNING]
> **Astronaut-sovereign is not a drop-in replacement for the stock firmware.**
> It does not provide the same functionality as the factory software.
>
> **Before flashing, make and verify a full backup of your own device's factory firmware.**
> Flashing overwrites the original firmware and bootloader. This project provides no factory image.
> Restoration has not been verified. [Backup and flashing instructions](docs/build.md#3-flash-device-owner-only)

Experimental research firmware for the desktop astronaut (PCB `taikongren_20260331_V1.2`) with a Tuya T5-E1-IPEX module.
This project gives the owner control over the firmware, hardware diagnostics and local assets.
The voice profiles still depend on Tuya for pairing and AI conversations. They do not use the XiaoZhi gateway.

**Source snapshot 0.5.0.** Earlier bench tests confirmed boot, UART commands, Wi-Fi scanning,
microphone capture and speaker playback. Later experiments drove the animated eyes and produced
LCD test images. Normal LCD rendering, button polarity, battery calibration and a complete cloud
conversation remain unverified for this public snapshot. The button is disabled by default until measured.

Start with [hardware validation](docs/validation.md) and the offline `bringup` profile.

Then follow the [Tuya Developer Platform walkthrough](docs/tuya-platform.md) for product setup, licence pickup and [the first Dutch conversation](docs/first-conversation.md).

## Quick start (Ubuntu 22.04 or 24.04)

```bash
cd Astronaut-sovereign  # from the repository root
sudo apt-get install lcov cmake-curses-gui build-essential ninja-build wget git python3 python3-pip \
    python3-venv python3-pil python3-serial libc6-i386 libsystemd-dev
scripts/setup_sdk.sh       # fetches TuyaOpen v1.10.0 and adds the Taikongren V1.2 board
scripts/test.sh            # tests without a device
scripts/build.sh bringup   # hardware test image, needs no licence or product ID
```

Then flash it yourself and work through the validation checklist. For the talking image, put your product
ID in `app/config/local.config` and run `scripts/build.sh minimal`. Details: [docs/build.md](docs/build.md).

## Images

| Profile | Purpose | Needs cloud |
|---|---|---|
| `bringup` | Tests each hardware part from the serial console | No |
| `minimal` | Conversation, LCD, audio and PETRA; LED face, ambient light and battery off | Yes |
| `petra` | Everything plus the PETRA test interface and conversation log | Yes |
| `demo` | Everything, without any test interface | Yes |

## Controls after button calibration

| Action | Result |
|---|---|
| Hold | On. While on, hold 2 s to switch off |
| One short press | Talk. The device hears when you stop, answers, and listens again for a follow-up |
| One short press during an answer | Interrupts it and listens |
| Five short taps | Removes the pairing and Wi-Fi settings, then restarts |

In the demo profile on battery the device switches itself off after 10 minutes offline or 60 minutes unused, with a spoken warning.
Listening ends after 30 seconds without speech. Volume is set in the app, or by voice if the agent has device control.

## Layout

| Path | Content |
|---|---|
| `boards/taikongren/` | Pins, drivers and power control. Knows nothing about the character |
| `app/` | Application. Knows no pin numbers and holds no character text |
| `assets/characters/` | Character packs: portrait, sounds, texts, colours, expressions |
| `assets/agent/` | Prompt template for the Tuya AI agent |
| `patches/` | The only two changes to the SDK: a board list entry, and approval before an update |
| `scripts/`, `tests/` | Build, packaging checks and tests that run on a PC |
| `docs/` | [Architecture](docs/architecture.md), [hardware](docs/hardware.md), [decisions](docs/decisions.md), [PETRA protocol](docs/petra-protocol.md), [requirements](docs/requirements.md), [stock log analysis](docs/stock-log-analysis.md), [build](docs/build.md), [validation](docs/validation.md) |

## Another character

Copy `assets/characters/placeholder` to `assets/characters/private-example`, replace the files, edit
`character.json`, and run `scripts/build.sh demo assets/characters/private-example`. Folders whose name starts
with `private` are ignored by git. The included astronaut is a neutral placeholder.

## Licence

Apache-2.0. `app/src/astro_main.c` follows the structure of TuyaOpen's `your_chat_bot` (Copyright Tuya Inc.).
No code from the stock firmware is included.
