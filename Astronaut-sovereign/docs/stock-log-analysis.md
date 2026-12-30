# Analysis of the stock firmware logs

Three captures of firmware V2.0.6, 28 December 2026, compared with the flash analysis and with TuyaOpen v1.10.0.
"L" numbers are lines in a private, sanitised capture kept outside this repository.

- **Confirmed**: visible in the log or in source code.
- **Hypothesis**: fits the evidence, not proven.
- **Open**: the evidence cannot decide.

## Conclusion

All three captures start after the pairing was already lost, so **the logs cannot show why it was lost**. They do show why
one new pairing attempt failed: the device saw the network at about -70 dBm, asked to join, and got no visible answer. It
never reached the password check. A weak radio path is the first thing to rule out for these later failures.

**Two separate failures.** According to the owner, the first loss of connection happened *before* the shell was opened. An
antenna lead that came loose during disassembly therefore cannot explain it. It can only explain later failures, such as
the attempt in capture 1.

## 1. Pairing and reconnection

| Finding | Evidence | Class |
|---|---|---|
| The device was unpaired from the first line on; every start goes to pairing mode | L7-34, L638, L1342 | Confirmed |
| The app delivered network name, password and token over Bluetooth | L235-295 | Confirmed |
| Four connection attempts in 74 s: 1 and 3 found the network but failed; 2 and 4 did not find it | L334-464 | Confirmed |
| Attempts 1 and 3 stopped 0.83 s after the first authentication frame, at -70 and -69 dBm, with no reply logged | L364-365, L414-415 | Confirmed |
| A wrong password is not the cause of these two failures: that check comes later | Same lines | Confirmed |
| Ten seconds after the failure, the **app** ordered the device to reset | L509-531 | Confirmed |
| Capture 2: the phone connected twice over Bluetooth but sent nothing; the device hung up after 30 s | L2027-2162 | Confirmed |
| Capture 3 holds no pairing attempt | whole capture | Confirmed |

The failure code is `cause=18`. In the public header 18 means "group cipher not valid", which does not fit a failure this
early. The code comes from a closed driver, so its meaning here is **open**.

### Possible causes of the failed attempt in capture 1 (after opening)

| Hypothesis | For | Against | Test |
|---|---|---|---|
| Weak radio path: antenna lead loose, damaged or moved after opening the shell | Network found in only 2 of 4 tries; no reply; Bluetooth, which shares the radio, also stalled; the module needs an external antenna (IPEX) | Full scans did find 24 to 34 networks | Check the lead; `hw wifi` before and after |
| The access point ignores the device (blocklist, client limit, band steering, security mode) | No reply; other devices work | Does not explain "not found" | Access point log; phone hotspot on 2.4 GHz with WPA2 |
| Bluetooth and Wi-Fi compete for the radio | Bluetooth stayed connected during all attempts | Normal for this module | Retry with access-point pairing |

**Update after the first hardware test:** the same device now receives the owner's network at -64 dBm from about 10 m and sees 35
networks. A disconnected antenna is therefore unlikely. This tests receiving only; the failed attempts lacked a *reply*, which
also depends on transmitting. The first connection with `minimal` will show that.

### Possible causes of the original loss of pairing (before opening)

An antenna fault caused by disassembly is **excluded** here. A radio path that was already weak from the factory is still
possible, but would not explain a lost pairing by itself.

| Hypothesis | Basis |
|---|---|
| Seven quick power cycles | The firmware counts them and resets after seven; a start counts until 5 s have passed (L585-588, L1199). Someone trying to revive a device may do exactly this |
| Five quick button presses | Calls the unregister function (flash analysis) |
| Reset from the app or cloud | Seen once in capture 1 |
| Missing Wi-Fi by itself | **Open.** Nothing in the logs or the flash analysis shows this path |

## 2. SDK or application?

| Behaviour | Origin |
|---|---|
| Bluetooth and access-point pairing, four connection tries, then giving up | Tuya SDK (TuyaOS). TuyaOpen uses different code |
| Reset ordered by the app | Tuya app and SDK. **Also applies to Astronaut** |
| Seven-power-cycle reset, five-press reset | Application |
| Factory-test network search at each start (1.7 s) and UDP service on port 9898 for 90 s | Application |
| Network name and password in the log | SDK, at debug level |

TuyaOpen's network code was read, not assumed:

| TuyaOpen v1.10.0 | Consequence |
|---|---|
| Retries for ever and keeps the credentials | The failure to recover does not come from this code path |
| After the app has sent credentials, pairing mode stops and the client waits for ever | A failed pairing would hang. **Fixed in 0.3.0:** restart after 120 s |
| No event until the first cloud connection | A cold start without Wi-Fi would show "starting". **Fixed in 0.3.0** |
| Credentials are stored as unescaped JSON | A network name or password with `"` or `\` is lost at the next start. **Not fixed**; test N-9 |
| "Not authorised" from the cloud removes the pairing | By design; cannot be told apart from a cloud fault |
| Published updates are installed automatically | Do not publish an OTA rule before AST-014 is tested |

## 3. Pin mapping

| Item | Log | Result |
|---|---|---|
| P13, P24, P40 | `PinMap[Trig:13 Led:24 Spk:40 Net:64]` | Supports |
| P24 as PWM | `PWM(ch=1, pin=24)` | **Contradicts 0.2.0**, which used channel 4. In TuyaOpen that is P36. Fixed |
| P9 | `init key 9`, 2000 ms long press | Supports the pin. The level is in doubt since the first hardware test |
| P40 level | `spk io level 0` is the mute level | Supports |
| P21, ADC 6 | `cap pin:21, adc channel:6` | Supports |
| P34 | `pwm_gpio=34 bl_gpio=34` | Supports. The backlight can be dimmed |
| ST7789P3, 240 x 240, rotation 0 | driver and LVGL lines | Supports |
| UART2 face | "Handshake Done" 1.77 s after start | Sending works; the line is timer-based and does **not** prove an answer |
| P22 USB | `usb:0` in every capture | Provisional. The owner will test it with `hw batt` |
| P12, P20, P14-P16, P17, P46 | not logged | No new evidence |

## 4. Audio

| Finding | Class |
|---|---|
| 16 kHz, 16 bit, mono; echo canceller with 20 ms frames; no digital microphone | Confirmed |
| Hardware echo canceller, then SpeexDSP, noise reduction and a neural voice detector; 200 ms to start, 1000 ms to stop | Confirmed |
| **The microphone path works:** two wake words were recognised in capture 3 (L3505, L3571) | Confirmed |
| Playback runs in real time: 9216 bytes take about 288 ms, as they should | Confirmed for the software side; no proof of sound |
| A loopback on MIC2 feeds the canceller | Hypothesis, slightly stronger; H-8 still needed |

Astronaut uses TuyaOpen's canceller and voice detector only. Quality can differ from the original.

## 5. Display and face

The stock screen shows "disconnect" for every kind of failure. Astronaut shows different states and logs the failing step.
The LED face starts in the same order and with the same delays as in this project.

## 6. Power, battery and reset

| Finding | Class |
|---|---|
| Battery scaling: 928 mV x 4.631 = 4297 mV, equal to the log. The board uses the first divider range | Confirmed |
| Absolute accuracy | Open; 4422 mV is implausible for a normal cell. Use H-9 |
| The stock firmware refuses readings above 4300 mV, so a full battery gives no reading. 0.2.0 copied this limit; now 4600 mV | Confirmed, fixed |
| The input is noisy: 118 to 204 mV spread at the pin, which is up to 0.9 V at the battery | Confirmed. Averages only |
| Start after power-on takes 1.8 s longer than after a software reset, which matches the delay before the power latch | Confirmed timing; supports P8 |
| All restarts are power-on (0) or the ordered reset (4); no crash or watchdog reset | Confirmed |

### Behaviour of the original device with USB (reported by the owner)

| Connected while switched off | Result |
|---|---|
| USB data cable to a PC | Does **not** start normally |
| Charge-only cable to the same PC | Starts by itself |
| USB power adapter | Starts by itself |

**Confirmed:** external power starts the device without the button, and the data lines make the difference, because the same
PC gave power in both cases. **Open:** why. Likely candidates are the chip's boot ROM, which may enter a USB download mode
when it sees a host, or a circuit on the data lines. If the boot ROM is the cause, Astronaut will behave the same.

## 7. Memory (stock firmware)

| Item | Value |
|---|---|
| Free SRAM at application start | 181,752 bytes |
| PSRAM heap | 9,043,968 bytes; 8,438,640 free before the screen starts |
| Thread stacks | 142,336 bytes |
| Screen buffers | 2 x 115,200 bytes and 2 x 11,520 bytes |

Long-term heap use is **open**: the longest capture lasts about four minutes. Astronaut logs `heap=` and `psram=` every minute.

## 8. What follows

Requirements N-1 to N-12 in [requirements.md](requirements.md) and the tests of the same number in
[validation.md](validation.md).
