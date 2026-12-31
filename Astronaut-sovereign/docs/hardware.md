# Hardware

PCB `taikongren_20260331_V1.2`, module T5-E1-IPEX (BK7258), 8 MB flash, 16 MB PSRAM.

First functional tests were done on 29 December 2026, see [validation.md](validation.md). **No voltage has been measured yet.**

- **Confirmed**: the stock V2.0.6 firmware uses the pin for this function. The pins marked * are also named in its log.
- **Probable**: follows from elimination or from platform defaults.
- **Unknown**: the stock firmware drives the pin; its role is not known.

## Pin map

| Pin | Function | Class | Check with |
|---|---|---|---|
| P8 | Power latch, high = stay on | Confirmed | Stage 1 |
| P9* | The button | Pin confirmed on the device. **Level provisional**: high while pressed in the first test, low according to the stock firmware | `hw keys` |
| P13* | Second key input, low = pressed | Confirmed in the stock firmware; connection unknown | `hw keys` |
| P12 | Output, high from start | Unknown | Multimeter |
| P20 | Output, high while active | Unknown, perhaps a supply switch | Multimeter |
| P17 / P46 / P34* | LCD DC / reset / backlight | Confirmed | `hw lcd test` |
| P14 / P15 / P16 | LCD clock / select / data | Probable | `hw lcd test` |
| P30 / P31 | LED face RX / TX, seen from the module | Probable | `hw face 0` |
| P24* | Dimmed LED output | Confirmed: chip PWM4, TuyaOpen channel 1. Ambient light probable | `hw light on` |
| P40* | Amplifier enable, high = on | Confirmed on the device | `hw tone` |
| P21 (ADC channel 6)* | Battery voltage | Confirmed; divider assumed | `hw batt` |
| P22 | USB present, high | **Provisional**: in the stock firmware, but its log never showed USB | `hw batt` |
| P23 | Charging, low | Confirmed | `hw batt` |
| P10 / P11 | UART0 | Confirmed by the owner: whole flash read twice at 115200 and 460800 baud, identical hashes. Silent in the stock firmware | Console |
| P0 / P1 | UART1 log on the DEBUG pads | Stock log confirmed on these pads; baud rate to be confirmed (460800 assumed) | Log output |

## Measurements that resolve the open points

| # | Question | Measurement | If different |
|---|---|---|---|
| H-1 | What do P12 and P20 do? | Voltage on the LCD, LED board and amplifier supplies with `TAIKONGREN_ENABLE_AUX_RAILS` on and off | Name the pins; adjust `board_power_off()` |
| H-2 | Is the LCD bus right? | `hw lcd test` | Continuity P14/P15/P16 to the LCD connector, battery and USB disconnected |
| H-3 | Offset and rotation | Is the white border complete, red top left? | `TAIKONGREN_LCD_X_OFFSET`, `_Y_OFFSET`, `_ROTATE_180` |
| H-4 | LED face pins and level | `hw face 0..5`; logic analyser on the connector | Pins in `taikongren_pins.h` |
| H-5 | What are expressions 4 and 5? | `hw face 4`, `hw face 5` | Use them in `character.json` |
| H-6 | Bit order of LED bitmaps | `hw face byte0`, then `hw face bit0` | Document here, then design bitmaps |
| H-7 | Does the amplifier need the three start pulses? | Volume and noise of `hw tone`; amplifier marking | `TAIKONGREN_AMP_PULSE_COUNT=3` |
| H-8 | Is MIC2 a speaker loopback? | Speech clear in `minimal`? | `TAIKONGREN_ENABLE_AEC=n` |
| H-13 | Level of P9 released and pressed | Multimeter against battery minus | Set `TAIKONGREN_BUTTON_ACTIVE_...` |
| H-12 | Does P22 show external power? | `hw batt` with nothing, with an adapter, with a charge-only cable, with a data cable | Correct the pin; until then inactivity switch-off may act wrongly |
| H-11 | Is the antenna connected? | Look at the IPEX lead; `hw wifi <network>` at 1 m from the access point, then in the shell | Reseat or replace the lead |
| H-10 | Is P13 connected? The device has one button, the stock firmware reads two | Press the button during `hw keys` and see whether `second` changes | Nothing to change; this firmware uses only P9 |
| H-9 | Battery divider | Multimeter on the battery against `hw batt`, USB unplugged | `TAIKONGREN_BATTERY_TRIM_PERMILLE` = measured x 1000 / reported |

## Button

The first test shows P9 low when released and high when pressed. That points to a pull-**down**, not a pull-up, and is common in
circuits where the button also switches the supply on. It has to be measured: battery minus to P9, released and pressed.

Then add one line to `local.config`:

```
CONFIG_TAIKONGREN_BUTTON_ACTIVE_HIGH=y        # P9 rises when pressed
CONFIG_TAIKONGREN_BUTTON_ACTIVE_LOW=y         # P9 falls when pressed
```

Until then the button is ignored in every image. With the wrong choice the released button counts as held down, and the device
switches itself off 2 seconds after the first press. 0.4.0 had that fault.

## Battery

**Not calibrated.** The expected chain is:

| Step | Value | Basis |
|---|---|---|
| Resistor divider | about 4.08 | Factor in the stock firmware; probably the resistors |
| Extra correction | 1.135 | Factor in the stock firmware; purpose unknown, probably an ADC correction |
| Total used now | 4.631 | Product of both |

The ADC reads channel 6 with 16 samples; the two lowest and two highest are dropped. The SDK turns ADC counts into millivolts
with two calibration values. The stock log reports `uncali sdmadc value:[0 0]`, so this chip may have no factory calibration and
the SDK may use general defaults. The two software stacks can then read the same voltage differently.

The first test gives about 1011 mV at the pin (middle of 948 to 1074):

| Factor | Battery | Judgement |
|---|---|---|
| 4.631 | 4682 mV | Impossible for a lithium cell |
| 4.08 | 4125 mV | Plausible while charging |

So the extra 1.135 probably does not apply here. That is a **hypothesis**. The limit stays at 4300 mV, the highest plausible cell
voltage; the increase to 4600 mV in 0.3.0 was a mistake and has been undone. After measuring:

`CONFIG_TAIKONGREN_BATTERY_TRIM_PERMILLE` = factor x 1000 / 4.631. For 4.08 that is 881.

The charging current raises the voltage, so measure with USB unplugged.

## Audio recording length

The platform code contains the chip maker's voice detector. It passes no data to the application during silence; a comment in the source
says so for microphone tests. The recording of 109 whole blocks fits this. A wrong sampling rate would change the pitch of the
playback. `hw loop full` switches the detector off and prints the timing, which separates the possible causes:

| Result of `hw loop full` | Cause |
|---|---|
| About 96,000 bytes, gaps about 20 ms | Voice detector. No fault |
| First data late, then complete | Start-up delay |
| Regular gaps above 20 ms | Lost blocks or a wrong rate |

The timer is not the cause: recording runs for 3.3 s and stops at 96,000 bytes.

## USB

Use a power adapter or a **charge-only cable** for all tests. With a data cable to a PC the original device does not start.
Astronaut may behave the same. UART0 needs a separate serial adapter.

## LED face protocol

UART2, 9600 baud, 8N1 (probable): `55 | length | command | payload | sum | A5`. Length is payload + 1; sum is the low
byte of all bytes before it.

| Command | Payload | Meaning |
|---|---|---|
| 00 | 0 to 5 | Expression: 0 listen, 1 upload, 2 think, 3 speak, 4 and 5 unknown |
| 01 | 00 | Default face |
| 02 | 5 bytes | Bitmap, probably 5 x 8 |
| 03 | 1 byte | Control: FF, 03, 01, 00 at start; 02 at switch-off |

## Safety behaviour

| Mechanism | In this firmware |
|---|---|
| Charging and cell protection | Hardware; no pin or setting is touched |
| Low-battery switch-off | Three readings at or below 3300 mV without USB. Off in `bringup` and `minimal` |
| Inactivity switch-off | Separate from low battery; see [requirements.md](requirements.md), W-1 to W-8. Never while external power is present or unknown |
| Switch-off by button | 2 s hold; ignored until the button has been released once after start |
| Supply after switch-off | P20, amplifier, backlight and LEDs go low, then the latch |
| Bootloader, eFuse, OTP | No eFuse or OTP writes by this code. The full image does replace the bootloader in flash |

In `bringup` and `minimal` nothing watches the battery. Use USB power or supervise the device.
