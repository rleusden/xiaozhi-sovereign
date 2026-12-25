# DoBi interaction · v0.5.5

Experimental firmware for the AI04 ESP32-C3 with 8 MiB flash. Keep the adjacent hardware-test directory for shared audio drivers and pin assignments. Back up the original firmware before flashing.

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
