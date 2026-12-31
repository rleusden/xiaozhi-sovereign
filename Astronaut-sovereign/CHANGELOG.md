# Changelog

## Unreleased

- Correct the astronaut board identity to Taikongren V1.2. See [migration steps](docs/build.md#existing-checkouts) for local overrides and existing SDKs.

## 0.5.0 - 2026-12-29

After the first test on the device. Compiled and tested on a PC; these changes have not run on the device.

- **Fixed:** with the button level seen in the test, 0.4.0 switches itself off 2 s after the button is first released. The button is
  now ignored until its level is set in the configuration.
- **Fixed:** `hw keys` printed "low" as 1. It now prints the electrical level.
- **Undone:** the battery limit of 4600 mV is 4300 mV again.
- `hw batt` shows pin levels, the mean and the unchecked result. `hw loop` shows timing; new `hw loop full`.
- Commands are repeated before the answer; keys are never shown.
- `minimal` and `petra`: new commands `talk`, `net`, `unpair yes`, and the `hw` tests that do not need the audio or display.

## 0.4.0 - 2026-12-29

Compiled and tested on a PC, not yet run on a device. The bring-up tests are unchanged; the 0.3.0 bring-up image stays usable.

- Automatic switch-off on battery: 10 minutes offline, 60 minutes unused, with a spoken warning. Off in `bringup` and `petra`.
- Updates are refused unless their MD5 was approved on the serial port.
- Documentation: USB cable behaviour, UART0 confirmed, first failure separated from later ones.
- Release files carry the version in their name.

## 0.3.0 - 2026-12-29

Compiled and tested on a PC, not yet run on a device. **Do not flash 0.1.0 or 0.2.0.**

Needed before the first flash:
- **Fixed:** the ambient light used the wrong PWM channel and would have driven P36 instead of P24.
- **Fixed:** a full battery was refused as invalid. `hw batt` now shows the noise of the input.
- **Fixed:** text with `%` could crash the device through the platform's log function.
- New `hw wifi` command to check the antenna without credentials.

Network:
- A cold start without Wi-Fi shows "offline". A failed pairing restarts pairing after two minutes.
- The failing step is logged; retries are paced up to 60 s; `demo` logs only warnings from the first line.

PETRA protocol 2: `reset_session`, `boot_id`, `uptime_ms`, `network`.

## 0.2.0 - 2026-12-29

Compiled and tested on a PC, not yet run on a device.

- One button: short press talks, long press switches on and off, five taps remove the pairing.
- **Fixed:** in 0.1.0 a talk key held at start-up removed the pairing. If the single button also drives that input,
  switching on could have unpaired the device.
- PETRA test interface with JSON Lines on UART0. Replaces the `say` command.
- New `petra` image. `demo` contains no test interface, and the build checks this in the image itself.
- **Fixed:** the SDK logged speech and answers even with the transcript switched off. `demo` now logs only warnings
  and errors after start-up.
- Own serial console: long input is refused, not cut off.
- Volume steps on the button and the `netreset` command are gone.

## 0.1.0 - 2026-12-29

First implementation. Compiled and tested on a PC, not yet run on a device.

- Taikongren V1.2 board support: power latch, keys, LCD, LED face, ambient light, audio, battery.
- Application: hold-to-talk conversation, portrait screen, LED expressions, volume, battery warning and
  switch-off, start-up and shutdown sounds, pairing reset.
- Replaceable character packs with a neutral placeholder.
- Serial test commands and transcript lines for automated tests.
- Licence storage that never reads or writes OTP.
