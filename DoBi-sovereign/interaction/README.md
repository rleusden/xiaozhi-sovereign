# DoBi interaction · v0.5.5

> **Reversibility by design**
>
> This research firmware must preserve the option to restore the original JoyInside firmware on the same device. Leave all eFuses unchanged, including unused bits. Before the first flash, save a complete 8 MiB backup for this device, verify its checksum and record a read-only eFuse baseline. Keep these records private.
>
> A backup alone does not demonstrate recovery. Verify that the restored firmware boots and test JoyInside authentication separately. Cloud access also depends on the device registration and service availability.

Experimental firmware for the AI04 ESP32-C3 with 8 MiB flash. Keep the adjacent hardware-test directory for shared audio drivers and pin assignments. Back up the original firmware before flashing.

## Design decisions and trade-offs

### C1 — Preserve the factory eFuse state

- **Decision** — Keep flash encryption, Secure Boot and eFuse-based anti-rollback disabled on this research device. Reject build or provisioning changes that burn eFuses.
- **Rationale** — Programming even unused bits can change which images the chip will boot. Restoring flash cannot undo those changes.
- **Consequences** — Treat Wi-Fi credentials in NVS as readable by anyone with physical access. Use an isolated lab network and protect the device and its backups.

### C2 — Use one application slot and an early power latch

- **Decision** — Use a single 5 MiB `factory` slot at `0x10000` and a custom bootloader hook that controls GPIO21.
- **Rationale** — A single slot keeps serial deployment simple during development. The hook holds power early enough for the application to start on battery.
- **Consequences** — Updates require physical access. There is no OTA slot or automatic rollback. Use the application-only upgrade below only with a compatible bootloader and partition layout.

### C3 — Require a specific gateway protocol

- **Decision** — Use version 1 of the gateway protocol over WSS. The device advertises 16 kHz capture and requires 24 kHz playback in the server's `hello`. Both directions use mono Opus with 60 ms frames.
- **Rationale** — Fixed audio parameters keep the gateway and the device's encoder and decoder in sync without negotiating formats.
- **Consequences** — The server must supply a 36-character `session_id` containing only hexadecimal digits and hyphens. Send each inbound text or binary message as one unfragmented WebSocket frame of at most 1,536 bytes. Check these constraints when changing gateways or proxies.

### C4 — Prioritise encoding time on the ESP32-C3

- **Decision** — Encode speech in Opus VoIP mode at 20 kbit/s with complexity 0.
- **Rationale** — The single CPU core also handles TLS and WebSocket traffic. The lowest complexity setting leaves more time for those tasks.
- **Consequences** — Speech quality may suffer. Compare recorded speech and upload stalls under the same network conditions before increasing complexity.

### C5 — Limit runtime and keep shutdown final

- **Decision** — Shut down after 15 minutes of inactivity or 60 minutes of total uptime. Activity resets only the idle timer.
- **Rationale** — Bound battery use even if the device continues to register activity.
- **Consequences** — The uptime limit also applies during a demonstration on USB. If USB keeps the CPU powered after the latch is released, the firmware stays in the shutdown loop. It does not resume listening.

### C6 — Preserve GPIO21 during the bootloader handoff

- **Decision** — In `hold_power()`, set the active level before calling `gpio_config()`, then assert it again afterwards.
- **Rationale** — The bootloader already holds GPIO21 high. Preloading the output helps prevent a brief low pulse that could cut battery power during reconfiguration.
- **Consequences** — Preserve this order when refactoring. Test cold starts on battery with USB disconnected, since USB power can mask a latch failure.

## Configure and build

1. Edit `main/endpoint.h`. Replace both example hosts with your trusted gateway. Keep the exact bootstrap path, WSS port and path returned by the gateway. Use a valid TLS certificate. Restrict access to the bootstrap endpoint, which supplies a bearer token. Allow the device ID on the gateway.
2. Optionally add your own 24 kHz mono PCM16 WAV files (up to 10 seconds each) to `audio/`: greeting.wav, wifi.wav, shutdown.wav and power_off.wav. Missing prompts use serial text only. Keep recordings out of Git.
3. From DoBi-sovereign run `sh interaction/tests/run-host.sh` with Python 3 and a C++17 compiler. Run `sh build-xandria.sh` for Docker with ESP-IDF v6.1. Alternatively run `sh build-verified.sh` here in an activated ESP-IDF v6.1 environment.

## Flash

From interaction/build with the serial monitor closed, choose one command. Replace COM14 as needed.

- First installation or different partition layout: `esptool --chip esp32c3 -p COM14 -b 460800 write-flash 0x0 merged-binary.bin`. This replaces the bootloader, partition table and NVS contents.
- Upgrade from v0.5.2–0.5.4 with the same bootloader and 5 MiB factory partition: `esptool --chip esp32c3 -p COM14 -b 460800 write-flash 0x10000 dobi_interaction.bin`. This preserves NVS.

## Test a conversation

- Use `w` to configure Wi-Fi via USB or `a` for the temporary password-protected setup hotspot. Its local HTTP page is at 192.168.4.1. Credentials are stored in NVS after DHCP. Use `f` to forget them.
- Wait for clock sync. Use `g` to test HTTPS bootstrap and WSS hello without recording. The gateway may open a provider session.
- Tap power for the local greeting and first turn or type `v` to skip the greeting. Speak while the eyes are red. Tap to finish or wait up to 7.98 seconds. Audio is sent as 16 kHz mono Opus in 60 ms frames. Playback uses 24 kHz. Green eyes indicate playback.
- After Reply complete, blue eyes indicate that the microphone is off. Tap or type `v` within 30 seconds. Expect WSS reuse and WSS turn=2 without another bootstrap. Each completed answer resets the timer. ESC ends the wait. Other menu commands end the session. A tap during playback cancels the session.
- Wait 30 seconds after the final reply. Check for WSS idle timeout and one gateway disconnect. Wi-Fi remains available. Server limits, network errors or incomplete turns can close the connection earlier. Conversation memory depends on the backend.
- Use `?` for controls. Hold power for five seconds and release at purple. Local shutdown also applies after 15 minutes idle or 60 minutes uptime. Blocking network calls may delay button handling.

## Diagnostics

Check max_write_ms and writes_ge_60ms for upload stalls. The receive queue holds 12 messages and waits up to 500 ms for space. Check TTS end, frames, peak and waits alongside gateway logs. The reply limit is 45 seconds. Wi-Fi power saving is suspended during the connection and restored afterwards. Speech is streamed to your gateway and its configured services. Keep credentials, logs and recordings private.
