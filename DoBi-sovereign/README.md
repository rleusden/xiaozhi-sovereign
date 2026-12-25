# DoBi Sovereign

*The soul is in the software.*

<p align="center">
  <img src="images/dobi.webp" width="300" alt="Yellow DoBi robot with glowing blue eyes">
</p>

## [Interaction firmware v0.5.5](interaction/) · 25 December 2026

The ESP32-C3 now connects to the [Sovereign Gateway](../Docker-Gateway/) over HTTPS and WSS. After each reply the microphone switches off. Tap the button or type `v` within 30 seconds to ask another question on the same connection.

**Hardware test.** With the local Qwen 2.5 7B backend, the gateway logged five completed replies on one connection. It disconnected 30 seconds after the final reply. A separate session showed the same idle interval. Recall of a name was unreliable. A completed gateway response alone does not verify audible playback.

Configure your own endpoints before building. Voice recordings are private and optional. See the [build and test notes](interaction/README.md).

## Interaction firmware v0.4.6 · 25 December 2026

One DoBi retains the original JoyInside firmware for comparison. The second runs the ESP32-C3 interaction prototype with Wi-Fi setup over USB, synchronized eyes and local audio. Gateway conversations were added in v0.5.x.

**Manual shutdown passed on battery and with USB connected.** Hold the power key for five seconds until the eyes turn purple, then release. After 300 ms of stable release, the application drops GPIO21. The USB trace recorded a brownout and disconnect. The operator observed no unwanted restart on either supply. These tests establish functional shutdown on one unit. Standby current was not measured.

The interaction bootloader now holds GPIO21 low for up to 500 ms on selected reset paths when the key is released. Brownout protection remains enabled. Flash the complete merged image. The separate [hardware test](hardware-test/) retains its original bootloader.

Earlier 0.4.x tests confirmed Wi-Fi association, DHCP, local greeting playback and green-to-blue eye transitions. The 15-minute idle shutdown sequence was observed on v0.4.2. Repeat it on v0.4.6 and verify the 60-minute session limit. The [persistent daily quota](https://github.com/rleusden/xiaozhi-sovereign/issues/6) is separate.

The default volume is 50. Supply your own three local WAV files as described in the [build instructions](interaction/README.md). Voice recordings and compiled images are excluded.

## First milestone · Hardware test v0.3.1

On 24 December 2026 the modified DoBi recorded one second of speech and played it back intelligibly through its own speaker. This validates the local audio path on one AI04-C3 unit. The measurements below are operator observations and serial output. Individual clock lines and amplifier polarity have not been independently measured.

### Reproduce the test

From the repository root, with Docker available:

```sh
cd DoBi-sovereign/hardware-test
docker run --rm -v "$PWD:/project" -w /project espressif/idf:v6.1 sh build-verified.sh
```

The script checks both bootloader hook calls and the bootloader at offset zero in `build/merged-binary.bin`. Read the [backup, flashing and recovery instructions (Dutch)](hardware-test/README.md) before writing. Use the experimental unit only. Keep the original flash dump and device credentials private. Never reuse another unit's backup.

### Hardware evidence

| Test | Observation | Remaining question |
|---|---|---|
| Boot | ESP32-C3 rev 0.4, MXIC 8 MiB, ESP-IDF 6.1. USB Serial/JTAG on GPIO18/19 reached the menu. | Repeat cold starts without USB. |
| Power | GPIO21 driven high before and after bootloader initialization and in the app. | Verify hold and controlled release on battery. USB can mask power loss. |
| w | GPIO20 read 1 at 0 ms, 0 at 2420 ms and 1 at 2760 ms. Active-low key, approximately 340 ms pressed. | Long-press behavior and debounce. |
| l | GPIO2 drove four WS2812-compatible LEDs on AI04-RGB-5050-V1.2. GRB setting produced red, green, blue in sequence. | Confirm on further board revisions. |
| b | GPIO3, ADC1 CH3. Ten samples ranged from 2702 to 2711, mean 2704.3. | Compare with measured battery voltage at multiple charge levels. |
| i | SDA GPIO0, SCL GPIO1. Address 0x18 returned ID 0x8311. No ACK at 0x19 or 0x40 through 0x43. | No separate ADC identified by this limited scan. |
| m / p | ES8311, 24 kHz mono, 16-bit. MCLK 8, BCLK 7, WS 5, DIN 6, DOUT 4, PA 10 configured active high. Speech replay confirmed. | Investigate repeated I2S disable errors when reopening the codec. |

LED positions viewed from the front:

| Position | Left | Right |
|---|---|---|
| Top | D3 · index 2 | D2 · index 1 |
| Bottom | D4 · index 3 | D1 · index 0 |

### Audio measurements

| One-second capture | AC RMS | Absolute peak | DC offset |
|---|---:|---:|---:|
| m · 1 | 221.2 | 1186 | -112.5 |
| m · 2 | 973.8 | 4354 | -13.6 |
| m · 3 | 1327.8 | 7445 | -12.9 |
| p · audible replay | 3394.9 | 19122 | -13.3 |

Values are PCM sample units. On repeated opens, the log reported `i2s_channel_disable: the channel has not been enabled yet` twice, then the codec opened successfully. Count failures over repeated record/play cycles before enabling continuous conversations.

## Progress log

- 2026-12-25 · v0.5.5 · Multi-turn WSS verified on hardware with a 30-second idle timeout.

- **0.1** — Standalone diagnostic based on the [Freenove fork's audio code](../ESP32-Freenove-Firmware/main/audio/). Removed persistent settings and board dependencies.
- **0.2** — Four physical LEDs, GPIO20 key observation and GPIO21 power control.
- **0.3** — Early bootloader hooks. The menu became reachable over USB. The previous disconnect alone does not establish a brownout.
- **0.3.1** — Explicit I2C clock selection and recoverable identification errors. Codec identified and audio loopback confirmed.

## Next milestones

- [ ] Repeat cold starts and automatic shutdown on battery and calibrate the ADC. Leave GPIO12/13 untouched pending verification.
- [ ] Regression-test repeated I2S reopen cycles after the interaction firmware fix.
- [ ] Add a displayless XiaoZhi board with the early latch hook and Wi-Fi provisioning.
- [x] Verify conversion to 16 kHz mono Opus, 60 ms frames, OTA bootstrap and WSS against the [Sovereign Gateway](../Docker-Gateway/).
- [ ] Compare both robots with identical [PETRA](https://github.com/rleusden/PETRA) scenarios. Record firmware, backend, character settings and memory state with each run.
