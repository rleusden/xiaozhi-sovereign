# Changelog

## 0.5.17 - 2026-12-30

Compiled and tested on a PC; not yet run on the device.

- The licence was gone after flashing 0.5.16 on the device. The flash log shows a range that ends at 0x3DB160, far below the
  storage at 0x7ED000. **Cause not proven.**
- **Fixed, possible cause:** the SDK formatted the storage without a message when opening it failed once. In a simulation with
  the SDK's own code one failed opening loses the licence. SDK patch 0004: five tries, and only a blank area is set up.
- New: `storage` command and a `storage:` line at every start. `storage erase yes` works only when the storage is damaged.

## 0.5.16 - 2026-12-30

Compiled and tested on a PC; not yet run on the device.

- Confirmed on the device with 0.5.15: DP 2 and DP 4 arrive in the app; "Charging" and "Non Charge" are right.
- **Fixed:** the level jumped between 48 and 94 % within three minutes. Rules set by the owner: 32 samples per measurement
  (the limit of the SDK buffer), samples more than 200 mV from the median dropped, then a moving average (one minute, one measurement every 2 s).
- The level is reported after a change of at least 3 points, at most once every 2 minutes, also after a reconnect.
- A new charge status is reported within about 5 s instead of 20 s; it must be seen twice in a row.
- Measurements during speech are skipped, for at most 2 minutes.
- The low-battery warning and switch-off use the same average, so a short dip no longer counts.

## 0.5.15 - 2026-12-30

Compiled and tested on a PC; not yet run on the device.

- Battery level (DP 2) and charge status (DP 4) for the app: after every connection and when they change. The names for DP 4 are
  looked up in the product definition received from the cloud; nothing is sent when none fits.

## 0.5.14 - 2026-12-30

Compiled and tested on a PC; not yet run on the device.

- **Changed:** `minimal` now watches the battery: warning, switch-off when empty, and switch-off when unused. All with the
  provisional calibration at one voltage.
- Documentation: button actions of 0.5.13 confirmed on the device.

## 0.5.13 - 2026-12-30

Compiled and tested on a PC; the button has not yet been used with this firmware on the device.

- **Button on:** P9 is high while pressed, confirmed by `hw keys` and by a multimeter on the contacts.
- **Changed:** a short press (and `talk`) while listening stops listening. Switching off takes a hold of 7 s instead of 2 s; a
  press of 1.5 to 7 s does nothing. 
- Documentation: first spoken Dutch conversation on the device.

## 0.5.12 - 2026-12-30

Compiled and tested on a PC; not yet run on the device.

- **Changed:** LCD picture rotated back by 180 degrees, row offset 80 as in 0.5.5. The closed housing shows that the flat cable
  points up.

- Documentation: first pairing, activation and Dutch answer on the device, with 0.5.10. The larger stack of 0.5.11 was not needed
  for it.

## 0.5.11 - 2026-12-30

Compiled and tested on a PC; not yet run on the device.

- 0.5.10 on the device: Bluetooth pairing accepted, so UUID and AuthKey match. The message with the Wi-Fi details arrives in part;
  what follows is unknown.
- Test images show the parts of that message, and every start with its reset reason.
- Work queue stack 8192 instead of 5120 bytes in the images with cloud. A precaution; a shortage was not shown.

## 0.5.10 - 2026-12-30

Compiled and tested on a PC; not yet run on the device.

- SDK patch 0003: connection steps and the reason of a Bluetooth disconnect in the log; shown as `pair:` lines.
- Test images: `pair ble` and `pair both` choose whether the device also opens its own Wi-Fi network while pairing.
- 0.5.9 on the device: the phone connects twice and is gone after 2.4 s each time. No readable message arrives.

## 0.5.9 - 2026-12-30

Compiled and tested on a PC; not yet run on the device.

- Test images with cloud show the pairing steps and the reason of a failure on the serial console (`pair:`).
- First pairing attempts with 0.5.8: the app finds the device over Bluetooth, adding it fails, `net` stays `unpaired`. Open.

## 0.5.8 - 2026-12-30

Compiled and tested on a PC; not yet run on the device.

- **Changed:** eyes per state follow what the expressions show on the device: listen 4, upload and think 1, speak 2,
  switch-off 5.
- Documentation: portrait, rotation and row offset 0 confirmed on the device; battery is a 3.7 V protected cell.

## 0.5.7 - 2026-12-30

Compiled and tested on a PC; not yet run on the device.

- `bringup`: `hw lcd portrait` shows the portrait of the character pack.
- **Changed:** `minimal` now uses the LED face, which was confirmed on the device.
- Builds with a private character folder go to `out/<profile>-private/` and are never part of a release file.

## 0.5.6 - 2026-12-30

Compiled and tested on a PC; not yet run on the device.

- **Changed:** LCD picture rotated by 180 degrees, because the flat cable points down in the housing. Row offset 0 follows from
  this; to be confirmed on the device.

- Documentation: LCD fix and row offset 80 of 0.5.5 confirmed on the device.

## 0.5.5 - 2026-12-30

Compiled and tested on a PC; not yet run on the device.

- **Fixed:** black LCD. The wake-up command came 100 ms after reset instead of at least 120 ms, so the controller stayed asleep
  while its memory was filled correctly. Affected every image. To be confirmed on the device.
- **Changed:** LCD row offset 80 instead of 34, from a photo of `hw lcd stages`. To be confirmed with `hw lcd test`.
- Confirmed on the device: SPI at 13 and 48 MHz, commands and picture data by DMA, whole picture as one block.
- `hw lcd stages` refuses to run after the normal driver has been opened.

- Battery correction 919 instead of 1000, from five readings against a multimeter at 4132 mV. Provisional.
  While charging: 4273 mV calculated, 4256 mV on the multimeter.
- Documentation: USB detection (P22) and charging (P23) confirmed on the device.

## 0.5.4 - 2026-12-29

Compiled and tested on a PC; not yet run on the device.

- **Confirmed on the device:** `hw lcd slow` shows red and green. The LCD, its cable, the five signals and the start-up settings
  are right. The normal driver does not show a picture yet; cause unknown.
- `bringup` only: `hw lcd stages` moves from the working method to the normal driver in six steps, one colour each.

## 0.5.3 - 2026-12-29

Compiled and tested on a PC; not yet run on the device. The LCD stays black in 0.5.2 at 48 MHz as well.

- `bringup` only: `hw lcd slow` starts and fills the LCD bit by bit, without SPI hardware or display driver, and tries to read
  the controller. It separates a driver fault from a faulty LCD.
- Documentation: the five LCD signals and the 3.3 V supply measured correct on the board.

## 0.5.2 - 2026-12-29

Compiled and tested on a PC; not yet run on the device. For the LCD: backlight on, picture black in 0.5.1.

- **Changed:** `bringup` drove the LCD at 24 MHz, for which the SDK calculates a clock divider of 0. Now 48 MHz, like the stock
  firmware and the other images. The build refuses 14 to 26 MHz. Whether this was the cause must be shown on the device.
- `bringup` only: `hw lcd wire` sets the LCD signals low and high for a multimeter.
- Documentation: LED face, its data pin and the LCD backlight confirmed on the device; meaning of expressions 3 to 5.

## 0.5.1 - 2026-12-29

Compiled and tested on a PC; not yet run on the device. For the LED face, which does not react in 0.5.0.

- `bringup` only: `hw face test`, `start`, `ctrl0` to `ctrl3`, `wire`, `info`, and `hw p20 on|off`.
- Documentation: ambient light on P24 confirmed on the device; P20 is low after a cold start in the stock firmware; LED face
  settings confirmed as 9600 baud, 8N1; the licence steps in `build.md`.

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

- TAIKONGREN board support: power latch, keys, LCD, LED face, ambient light, audio, battery.
- Application: hold-to-talk conversation, portrait screen, LED expressions, volume, battery warning and
  switch-off, start-up and shutdown sounds, pairing reset.
- Replaceable character packs with a neutral placeholder.
- Serial test commands and transcript lines for automated tests.
- Licence storage that never reads or writes OTP.
