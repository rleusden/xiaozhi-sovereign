# Validation checklist

Work from top to bottom and stop at a failed gate. Fill in the result column. The build column shows what has been
checked without a device.

## Results so far

First test on the original TAIKONGREN with 0.4.0, 29 December 2026, by the owner. The LCD was **disconnected on purpose**; LCD, LED
face and ambient light were tested later that day with 0.5.0 and 0.5.1.

| Part | Observation | Status |
|---|---|---|
| Own firmware | Flashed, starts, answers on UART0 | **Confirmed.** The chip accepts our image |
| Speaker, amplifier (P40) | `hw tone` audible | **Confirmed** without the three start pulses. H-7: loudness still to be judged |
| Microphone | `hw loop` plays recorded speech | **Confirmed** with echo cancellation on. H-8: not a disproof of the loopback assumption |
| Recording length | 69,760 bytes = 109 blocks of 20 ms = 2.18 s in a 3.3 s window | **Explained in source, to be confirmed** with `hw loop full` |
| Wi-Fi reception | 35 networks, strongest -45 dBm; own network -64 dBm at about 10 m, two open doorways | **Confirmed** reception. Not tested: transmitting, 1 m, closed shell |
| Button P9 | Reported 1 when released and 0 when pressed. 0.4.0 printed "low" as 1, so the pin is **high while pressed** | **Provisional.** Contradicts the stock analysis; measure |
| P13 | Constantly high (0.4.0 printed 0) | Not driven by this button |
| P22, P23 | "usb=1 charging=1" | P23 low is certain. P22 is **not** proven: 0.4.0 also reported usb=1 because of P23 |
| Button | 0.5.13 `minimal`: talk, stop listening, interrupt, 3 s press ignored, 7 s switches off, switches on again (owner, 30 December 2026) | **Confirmed** |
| Battery | 0.4.0: pin 948 to 1074 mV, refused. Later: 4132.2 mV on the multimeter, pin mean 970.8 mV over five readings | **Provisional trim 919**; low-voltage check open, see hardware.md |
| Ambient light (P24) | `hw light on` and `off` work | **Confirmed** (GER-011) |
| LED face | 0.5.1: expressions 0 to 5 and default visible; `off` has no effect | **Confirmed** (GER-010a). Bitmaps open |
| LCD | Backlight on, picture black in 0.5.1 and 0.5.2. `hw lcd wire`: SCK, MOSI, CS, DC, RST switch correctly, 3V3 present (owner). 0.5.3: `hw lcd slow` shows red, then green | **LCD, cable, pins, SPI and DMA confirmed** (`hw lcd stages` 1 to 5). 0.5.4 normal driver: black, although the pattern was in the LCD memory. **0.5.5: `hw lcd test` shows all four colours, not mirrored, centred** (owner photo, 30 December 2026). The top was at the flat cable, which points down in the housing: rotated in 0.5.6. 0.5.7: portrait complete and not mirrored. In the closed housing it was **upside down: the cable points up**. Rotated back in 0.5.12 to the position that was centred in 0.5.5 |
| Licence | None installed | As expected |

## What you need

- USB-serial adapter at 3.3 V on UART0, and preferably a second one on the DEBUG pads for the log.
- Multimeter. A logic analyser helps for the LED face.
- USB power for the first tests: an adapter or a **charge-only cable**, not a data cable to a PC.

Log: `. sdk/export.sh && cd app && tos.py monitor -b 460800`. Commands: any terminal at 115200 baud with line ending CR LF.
If the DEBUG pads give no log, add `CONFIG_TAIKONGREN_LOG_ON_UART0=y` to `local.config`. The log then shares UART0 at a
different speed from the commands, so use it only to find a start-up fault.

## Stage 0: before writing

| Check | Pass when | Result |
|---|---|---|
| Backup hash | Both copies match the recorded SHA-256 | |
| Build | `scripts/test.sh` and `scripts/build.sh bringup` succeed on your computer | |
| **Antenna** | The IPEX lead is fully seated and undamaged | |
| Version | 0.3.0 or later. **Do not flash 0.1.0 or 0.2.0**. The bring-up tests are the same in 0.3.0 and 0.4.0 | |
| Unplugged continuity (optional) | P14, P15, P16 reach the LCD connector | |

## Stage 1: does it start? Image `bringup`

First with USB power, then on battery. **On battery, hold the button for at least 3 seconds** the first time: the
device stays on only once the firmware has set the latch. How long that takes is not known yet.

| ID | Test | Pass when | Result |
|---|---|---|---|
| GER-001a | Power on with USB, 10 times | Log shows `[ASTRO] bring-up image ready` 10 times | |
| GER-001b | Power on with battery only, 10 times | Stays on after the button is released | |
| GER-001c | Leave on for 30 minutes | No new start-up lines; `heap=` stays stable | |
| U-1 | Switched off: connect an adapter, then a charge-only cable to a PC | Note whether it starts by itself | |
| U-2 | Switched off: connect a data cable to a PC | Note the result and any log. Same as the original: not a fault of this firmware | |
| U-3 | Running: connect a data cable | Keeps running | |
| GER-002 | Type `hw` on UART0 | The command list appears | **Passed** |

**Gate: GER-001a must pass.** No output at all can mean that the chip rejects the image. Do not try to get around
that; send the log.

## Stage 2: hardware parts. Image `bringup`

| ID | Command | Pass when | If not | Result |
|---|---|---|---|---|
| Button | `hw keys`, press the button | `P9` changes. Compare both levels with the multimeter | H-13 | |
| GER-004 | `hw lcd test` | White line at top, bottom, left and right; red top left, green top right, blue bottom left, grey bottom right | H-2, H-3 | |
| GER-004b | `hw lcd red`, `green`, `blue` | Correct full colours | Note what you see | |
| GER-010a | `hw face 0` to `5`, `default` | Each gives a face. Photograph all | H-4, H-5 | |
| GER-010b | `hw face byte0`, `bit0` | Note which LEDs light | H-6 | |
| GER-011 | `hw light on`, `off` | Ambient light follows | H-1 | |
| GER-007 | `hw tone` | Clear 1 kHz tone for 1 s | H-1, H-7 | **Passed** |
| GER-006a | `hw mic`, speak | Peak clearly higher than in silence | H-8 | |
| GER-006b | `hw loop`, speak | You hear yourself | H-8 | **Passed** |
| GER-006c | Restart, then `hw loop full` | About 96,000 bytes, longest gap about 20 ms | Report the three times | |
| GER-006d | Restart, then `hw loop` in silence, and again while talking without pause | Few bytes in silence, nearly full while talking | - | |
| GER-012a | `hw batt` with no USB, adapter, charge-only cable, data cable | `usb` is 1 with every power source and 0 without | H-12 | |
| GER-012b | `hw batt` and a multimeter on the battery, USB unplugged, at two charge levels | Factor = battery mV / pin mean; the same at both levels | H-9 | |
| **Radio** | `hw wifi <network name>` at 1 m from the access point, 5 times | Found 5 times, stronger than about -50 dBm | H-11 | |
| Radio in the shell | Same, shell closed, at the place of use | Found 5 times; note the value | H-11 | |
| Off | `hw off` on battery | Device goes off completely | H-1 | |

The round panel hides the corners of the
test picture, so the white line shows only halfway along each side.

**Gate: do not start Stage 3 with a weak radio.** The original device failed to pair at -70 dBm.

## Stage 3: network and conversation. Image `minimal`

Works without LCD and LED face. Step by step: [first-conversation.md](first-conversation.md). Use external power: until the button
level is confirmed, the device cannot be switched off with the button.

Register the product and write the licence first ([build.md](build.md), section 4). Battery protection is off in this image.

| ID | Test | Pass when | Result |
|---|---|---|---|
| Licence | Start without a licence | `state=NO_LICENCE`, commands still work | |
| GER-003a | Pair with the app | `[ASTRO] online`, `state=IDLE` | |
| GER-003b | Router off for 2 minutes, then on | `state=OFFLINE`, then online without a restart | |
| GER-005 | Look at the screen | Portrait, coloured ring and status text; no tearing or shifted lines | |
| GER-008 | `scripts/petra_ask.py <port> "Wie ben jij?"` | Text answer and spoken answer | |
| GER-009a | Ask 10 Dutch questions | At least 9 understood and answered in Dutch | |
| GER-009b | Short press during an answer (or `talk`) | Speech stops within 1 second and the device listens | |
| GER-009d | Ask in a room with other people talking | Note how often it reacts to others or waits too long | |
| GER-009c | Talk for 10 minutes | No restart, no growing delay | |

## Stage 3a: network regression tests. Image `minimal`

Each test starts with a paired, working device. "Keeps pairing" means that it comes online again without the app. Read
`net=` in the log for the failing step. Tests N-1 to N-3 repeat the situation in which the original device was lost.

| ID | Test | Pass when | Result |
|---|---|---|---|
| N-1 | Switch off. Take it out of coverage, switch on for 10 minutes, off, on again, 5 times | `net=wifi_no_ap`; never `state=PAIRING` | |
| N-2 | Look at the screen during N-1 | Shows "offline" | |
| N-3 | Bring it back into coverage without touching it | Online within 90 s; keeps pairing | |
| N-4 | Leave the access point off for 2 hours | Attempts at most every 60 s; `heap=` stable; recovers | |
| N-5 | Measure current while offline | Record the value | |
| N-6a | Pair with a wrong password | Restart within about 2 minutes, then `state=PAIRING`; the next correct attempt works | |
| N-6b | Switch the access point off just after sending the password | Same | |
| N-6c | Stop the app halfway, 5 times | Pairing still possible without a restart by hand | |
| N-7 | Change the password; block DHCP; block DNS; block internet | `wifi_password` or `wifi_failed`; `dhcp`; `dns`; `cloud` | |
| N-8 | During each fault: hold the button 7 s | Switches off within 8 s | |
| N-9 | Network name or password with `"` or `\`, then restart | **Expected to fail** (SDK fault). Record the result | |
| N-10 | `demo` image: log from power-on during pairing and a conversation | No password, token, speech or answer. The network name does appear | |
| N-11 | Compare `t=` before and after the clock is set | Never goes back or jumps | |
| N-12 | Ten quick power cycles, then normal start | Keeps pairing | |
| N-13 | Repeat pairing on a second access point or 2.4 GHz phone hotspot | Works; separates device from network faults | |

## Stage 3b: PETRA interface. Image `minimal`, later `petra`

Close other programs on UART0. Save the serial output and run `tests/check_petra_stream.py` on it.

| ID | Test | Pass when | Result |
|---|---|---|---|
| P-1 | Restart the device | `boot`, then `ready` once online | |
| P-2 | Ask "Wat weet je van België, Zoë en één café?" | `ack` with the right `bytes`; answer text correct UTF-8 | |
| P-3 | Ask for a long story | Several chunks; `chunks` and `bytes` in `done` match; no gap in `seq` | |
| P-4 | Text of 1025 bytes; request over 4096 bytes | `text_too_long`; `line_too_long`; the next question works | |
| P-5 | Second question before `done` | `busy`; the first answer completes | |
| P-6 | "Mijn naam is Zoë." then "Hoe heet ik?" | The answer contains Zoë; same `session` | |
| P-7 | Press the button during an answer | One `error` `interrupted`, then a normal spoken conversation | |
| P-8 | Router off during an answer | One `error`, `offline` or `timeout`; later `ready` | |
| P-9 | 100 questions in a row | 100 end events, no gap in `seq`, no restart | |
| P-11 | `reset_session` when ready; during an answer | `session_reset` with a higher number, then `ready`; `busy` | |
| P-12 | "Mijn naam is Zoë.", `reset_session`, "Hoe heet ik?" | Zoë is not named. If it is, check whether persistent memory is on | |
| P-13 | After P-12: pairing, Wi-Fi, licence and character | Unchanged | |
| P-14 | Restart the device | Other `boot_id`; `session` starts again | |
| P-15 | Cause a timeout (block internet during a question), restore, `reset_session`, ask again | The answer holds nothing of the old question; 10 times | |
| P-16 | `reset_session` with the internet blocked | `session_failed` or `offline`; `ready` only after recovery | |
| P-17 | Ask it to repeat `100% zeker %s %n %d` | Normal answer; no restart | |
| P-18 | Volume 0 or speaker unplugged, then a question | `"spoken":true` although nothing is heard: shows the limit of this field | |
| P-10 | Send P-2 to the `demo` image | No `@PETRA` line appears | |

## Stage 4: full image. Image `petra`, final check with `demo`

Calibrate the battery (H-9) before leaving the device on battery.

| ID | Test | Pass when | Result |
|---|---|---|---|
| GER-010 | One conversation | LED face and ring show listen, upload, think, speak | |
| GER-012c | Run down the battery under supervision | Warning, then an orderly switch-off | |
| GER-013 | Switch on and off | Start and shutdown sounds complete | |
| Hold at start | Keep holding while switching on | Does not switch off again, pairing stays | |
| Off with USB | Hold 7 s with USB connected | Screen, LEDs and sound off; a press restarts it | |
| Pairing reset | Five short taps | Device restarts and waits for pairing | |
| Other taps | Two, three, four and six taps | Pairing stays | |
| Privacy | Speak to the `demo` image and read the log | No speech or answers in the log | |
| Endurance | `petra` image, 2 hours, a question every 5 minutes | No restart; `heap=` and `psram=` stable | |

## Stage 5: inactivity and updates. Image `demo`

First confirm P22 (GER-012a). To save time, set both limits to 2 and 4 minutes in `local.config`, then repeat W-2 and W-3 once with
the real values.

| ID | Test | Pass when | Result |
|---|---|---|---|
| W-1 | Adapter connected, offline, twice the limit | Stays on | |
| W-2 | Battery, access point off | Spoken warning at the limit, off 30 s later | |
| W-3 | Battery, online, unused | Same at the online limit | |
| W-4 | Battery: a conversation just before the limit | The time starts again | |
| W-4b | Press the button during the warning | Stays on | |
| W-4c | Connect the adapter, or switch the access point on, during the offline warning | Stays on | |
| W-5 | Switch on after W-2 with the network available | Online without pairing | |
| W-6 | Listen to the warning | Understandable; screen shows the text | |
| W-7 | Low battery while online and in use | Low-battery warning and switch-off work as in GER-012c | |
| W-8 | `petra` image on battery, 3 hours online without a question | Stays on until the low-battery limit | |
| O-1 | Publish a test update for the test device only, nothing approved | UART0 shows `Update refused: not approved`; version unchanged after 24 h | |
| O-2 | Approve another MD5 | Refused | |

Do not approve a real update until GER-014 is tested: no recovery from a failed update has been proven.

## Requirement status

| ID | Requirement | Code | Compiled | PC test | Device test |
|---|---|---|---|---|---|
| GER-001 | Start and stay on | Yes | Yes | Key guard | Starts; endurance and battery **not done** |
| GER-002 | Serial log | Yes | Yes | - | Commands passed; log on DEBUG pads open |
| GER-003 | Wi-Fi and reconnect | SDK | Yes | State logic | **Not done** |
| GER-004 | Round LCD | Yes | Yes | - | **Partly:** normal driver works in 0.5.5; portrait and orientation confirmed with 0.5.7. Screen in `minimal` open |
| GER-005 | Portrait | Yes | Yes | Generator | **Not done** |
| GER-006 | Microphone | SDK | Yes | - | Passed first test |
| GER-007 | Speaker | SDK | Yes | - | Passed first test |
| GER-008 | AI agent | SDK | Yes | - | **Not done** |
| GER-009 | Dutch conversation | Tuya account | - | - | **Not done** |
| GER-010 | LED expressions | Yes | Yes | Frames | **Not done** |
| GER-011 | Ambient light | Yes | Yes | - | **Not done** |
| GER-012 | Battery | Yes | Yes | Conversion, policy | **Not done** |
| GER-013 | Own sounds | Yes | Yes | Generator | **Not done** |
| GER-014 | OTA | No | - | - | Later |
| PETRA | Serial test interface | Yes | Yes | Protocol, client | **Not done** |

## What to send back

1. The log from power-on for the failed test, and the profile name.
2. Output of `hw batt` and `hw keys`; photos of the LCD test and each expression.
3. Measurements from [hardware.md](hardware.md) (H-1 to H-9) as far as you have them.

Do not send the flash backup, the AuthKey, or logs made while pairing. Logs of `minimal` and `petra` contain everything
that was said.
