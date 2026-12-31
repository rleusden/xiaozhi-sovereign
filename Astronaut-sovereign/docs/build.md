# Build, flash and register

## Existing checkouts

The astronaut uses PCB `taikongren_20260331_V1.2` and TuyaOpen target `TAIKONGREN_V1_2`.
The previous target name `A53M_ASTRONAUT` was a misidentification. This firmware does
not establish compatibility with the separate A53M product.

1. Back up your private `app/config/local.config` outside the repository. Rename
   `CONFIG_A53M_*` entries to `CONFIG_TAIKONGREN_*`, including disabled settings.
   Remove any local board selection override. Each profile selects the board.
2. Run `scripts/setup_sdk.sh` again. It migrates the original SDK registration on the
   pinned revision and leaves the old board directory unused. If you have local edits to
   the old registration, point `TUYAOPEN_DIR` at a fresh absolute path for both scripts.
3. Rebuild the profiles you use. Update scripts matching image names to use the
   `taikongren_astronaut` project prefix. Keep old images separate from new builds.
   Verify the configured firmware key before any OTA rollout.

## 1. Build on Ubuntu

Install the packages from the README. Python 3 and an internet connection are needed; the SDK downloads its own
compiler and T5AI platform on the first build.

```bash
scripts/setup_sdk.sh
scripts/test.sh
scripts/build.sh bringup
```

To use an existing SDK checkout at the pinned commit, set `TUYAOPEN_DIR=/path/to/TuyaOpen` for both scripts.

If you move the SDK folder after a build, its cache still holds the old path and the build stops with
"configured for project". Run `git -C sdk/platform/T5AI clean -fdX` once.

Profiles: `bringup`, `minimal`, `petra` and `demo`, see the README.

Results are in `out/<profile>/`:

| File | Use |
|---|---|
| `*_QIO_*.bin` | Complete image for flashing over serial |
| `*_UA_*.bin` | Application part, requested by some Tuya upload forms |
| `*_UG_*.bin` | OTA update file, not used yet |
| `app.elf` | Needed to decode a crash log. Keep it with the image |

### What has been compiled

Built in Ubuntu packages of Arm GCC 10.3-2021.07, because the SDK's download host was not reachable in the build
environment. The SDK normally installs 10.3-2021.10. Your sizes and hashes can therefore differ.

| Image | Product ID | Application / limit (bytes) | QIO size |
|---|---|---|---|
| `your_chat_bot`, unmodified, T5AI_MOJI_1_28 | example | 2,760,704 / 3,670,016 | 4,182,368 |
| `bringup` | dummy | 1,032,192 / 3,670,016 | 2,349,952 |
| `minimal`, `petra`, `demo` | dummy | 2,629,632 / 3,670,016 | 4,043,104 |

The last three have the same size because the file is padded; their contents differ. An image without a product ID is smaller, because the compiler leaves the cloud code out.

## 2. Settings

Profiles are in `app/config/`. To add your product ID:

```bash
cp app/config/local.config.example app/config/local.config   # ignored by git
```

Any switch from `boards/taikongren/Kconfig` or `app/Kconfig` can go into `local.config`, for example:

```
CONFIG_TAIKONGREN_AMP_PULSE_COUNT=3
# CONFIG_TAIKONGREN_ENABLE_AEC is not set
```

Settings in `local.config` apply to all profiles. Never put a UUID or AuthKey there.

## 3. Flash (device owner only)

> [!WARNING]
> **Do not flash without a verified full backup of your device's factory firmware.**
> This experimental firmware does not offer the same features as the stock firmware.
> **This replaces the original firmware, including the bootloader in flash.** Restoring the backup has not been
> proven. Do not use "erase chip", and leave every eFuse, OTP, secure-boot and encryption option alone.

1. Read the entire flash twice into separate files before writing anything. Verify that both files match
   the full flash size and have identical SHA-256 hashes. Stop if either check fails. Keep both copies
   offline and private because they may contain device credentials.
2. Connect UART0 (3.3 V) and power: an adapter or a charge-only cable, not a USB data cable to a PC. Close other serial programs.
3. Flash the profile you built last:

   ```bash
   . sdk/export.sh && cd app && tos.py flash
   ```

   When the tool waits for a reset, reset the module the same way as for your flash backup.
4. After the first flash, read the whole flash again and compare `0x7FE000-0x7FEFFF` (radio calibration) with the
   backup. It must be identical. Then never write one device's dump to another device.

The images end below `0x3DC000`. The original identity areas (`0x7CD000` and `0x7DD000`) and the radio calibration
are outside them. The firmware stores its own settings in `0x7ED000-0x7FCFFF` and may format that area.

## 4. Register the product (device owner only)

Follow the [Tuya Developer Platform walkthrough](tuya-platform.md) to register your T5 firmware,
collect a licence and pair the device.

### Which files does Tuya need?

| Purpose | Upload | Status |
|---|---|---|
| Run and activate a device that you flash yourself | The platform may require firmware registration before licence pickup | Test with your account |
| OTA updates or ordering flashed modules | Firmware version `xx.xx.xx` with the QIO, UA and UG files the form asks for | Later (AST-014). The device refuses it until you approve its MD5, see below |

Check the requirements for your product and licence before enabling a firmware version. Keep OTA rules disabled during initial testing. If the PID has more than one firmware, set `CONFIG_ASTRO_FIRMWARE_KEY`.

### Approving an update

`out/<profile>/MD5-for-ota-approve` holds the MD5 of the update file. On UART0:

```
ota-approve <md5>
```

The approval works once and only for that file. `ota-revoke` withdraws it. Installing has not been tested yet.

## 5. Release files

`scripts/package.sh` writes releases to `out/releases/`. It creates `astronaut-sovereign-<version>.tar.gz`, and `astro-bringup-<version>.zip` if that image has been built.
The version comes from `app/config/demo.config`; all profiles must have the same one.

## 6. Before sharing

Run `scripts/check_secrets.sh`. Logs made during pairing contain a short-lived pairing token and network details.
