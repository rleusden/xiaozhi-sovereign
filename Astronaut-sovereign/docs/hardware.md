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
| P9* | The button | Pin confirmed on the device. Confirmed: high while pressed | `hw keys` |
| P13* | Second key input, low = pressed | Confirmed in the stock firmware; connection unknown | `hw keys` |
| P12 | Output, high from start | Unknown | Multimeter |
| P20 | Output. Stock firmware: low after a cold start, high after waking, low before switch-off. This firmware: high | Unknown. **Not needed for the LED messages:** the stock firmware lowers it before it sends the sleep message | `hw p20 off` |
| P34* | LCD backlight | Confirmed on the device | `hw lcd test` |
| P17 / P46 | LCD DC / reset | Confirmed on the device with `hw lcd slow` | `hw lcd wire` |
| P14 / P15 / P16 | LCD clock / select / data | Confirmed on the device with `hw lcd slow` | `hw lcd wire` |
| P31 | LED face TX, seen from the module | Confirmed on the device: the expressions follow the commands | `hw face 0` |
| P30 | LED face RX | Probable; nothing received yet | `hw face info` |
| P24* | Dimmed LED output | Confirmed on the device as the ambient light | `hw light on` |
| P40* | Amplifier enable, high = on | Confirmed on the device | `hw tone` |
| P21 (ADC channel 6)* | Battery voltage | Confirmed; divider assumed | `hw batt` |
| P22 | USB present, high | Confirmed on the device: 0 without USB, 1 with the adapter | `hw batt` |
| P23 | Charging, low | Confirmed on the device: 1 without USB, 0 with the adapter | `hw batt` |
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
| H-13 | Level of P9 | Done, see "Button" | Nothing |
| H-12 | Does P22 show external power? | `hw batt` with nothing, with an adapter, with a charge-only cable, with a data cable | Correct the pin; until then inactivity switch-off may act wrongly |
| H-11 | Is the antenna connected? | Look at the IPEX lead; `hw wifi <network>` at 1 m from the access point, then in the shell | Reseat or replace the lead |
| H-10 | Is P13 connected? | Done: it does not react to the button | Nothing; this firmware uses only P9 |
| H-9 | Battery divider | Multimeter on the battery against `hw batt`, USB unplugged | `TAIKONGREN_BATTERY_TRIM_PERMILLE` = measured x 1000 / reported |

## Button

**Confirmed on the device, 30 December 2026: P9 is high while pressed.**

| Button | Contacts of the button | `hw keys` |
|---|---|---|
| Released | About 4 V (battery) on one side only | P9=0, P13=1 |
| Pressed | About 4 V on both sides, the device switches on | P9=1, P13=1 |

So the button connects the battery to the supply circuit, and P9 follows it. The voltage on P9 itself was not measured; it must be
lower than the battery voltage, which is above what the chip's inputs allow. The original board provides for that.

While the button is held the supply stays on. After a 7 s hold the device therefore goes off completely when the button is released.
P13 does not react to the button.

## Battery

**Not calibrated.** The expected chain is:

| Step | Value | Basis |
|---|---|---|
| Resistor divider | about 4.08 | Factor in the stock firmware; probably the resistors |
| Extra correction | 1.135 | Factor in the stock firmware; purpose unknown, probably an ADC correction |
| Total used now | 4.631 | Product of both |

The ADC reads channel 6 with 32 samples (16 before 0.5.16), drops those more than 200 mV from the median and takes the mean. The SDK turns ADC counts into millivolts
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

**Measured by the owner, 29 December 2026** (Brymen 869s, USB unplugged):

| Multimeter | Pin mean | Factor | Trim |
|---|---|---|---|
| 4132.2 mV | 970.8 mV, mean of five readings (970 to 971) | 4.256 | **919** |
| 4256 mV | 1004 mV, one reading, USB adapter connected, P22 high, P23 low | 4.239 | 915; with 919 the result is 4273 mV, 0.4 % high |

The mean is stable to 1 mV although single samples spread by 130 mV. 919 is the default from the next version. Neither 4.631
nor 4.08 fits exactly. **4256 mV is above the usual 4.20 V limit of a lithium cell.** The owner reports a 3.7 V protected
cell, which normally means 4.20 V, about 4.25 V at most. The protection circuit is a last resort, not a charge limit. Charging
is controlled by the hardware, not by this firmware. Open: voltage at the end of charging, with P23 back at 1. Until then: no
unattended charging. Still needed: one reading near 3.7 V to show whether the error
is a factor or an offset.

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

UART2, 9600 baud, 8N1 (confirmed in the stock firmware): `55 | length | command | payload | sum | A5`. Length is payload + 1; sum is the low
byte of all bytes before it.

| Command | Payload | Meaning |
|---|---|---|
| 00 | 0 to 5 | Expression: seen on the device: 0 rolling eyes, 1 thinking, 2 talking, 3 playing music, 4 open and close, 5 sleep "zZ". The earlier reading of the stock firmware (0 listen, 1 upload, 2 think, 3 speak) does not match what they show |
| 01 | 00 | Default face: rolling eyes, open and close |
| 02 | 5 bytes | Bitmap, probably 5 x 8 |
| 03 | 1 byte | Control: FF, 03, 01, 00 at start; 02 at switch-off |

**29 December 2026:** expressions 3 to 5 and the default face work in 0.5.1. In 0.5.0 nothing was visible; the start-up
messages are the same, so the reason is unknown. `hw face off` (an empty bitmap) has no effect.
Observed in the stock firmware: its LED test sends control 01 before bitmaps, while normal start-up ends with control 00.
Hypothesis: bitmaps are only shown after control 01.

| Command (bringup, 0.5.1) | Shows |
|---|---|
| `hw face test` | Start-up, default face, control 01, 5 rows, 8 columns, all on |
| `hw face wire` | P31 low and high, 5 s each, measurable on the LED connector |
| `hw face info` | Whether the LED board ever sends anything |
| `hw p20 off` | The level after a cold start in the stock firmware |

## Safety behaviour

| Mechanism | In this firmware |
|---|---|
| Charging and cell protection | Hardware; no pin or setting is touched |
| Low-battery switch-off | Three readings at or below 3300 mV without USB. Off in `bringup` |
| Inactivity switch-off | Separate from low battery; see [requirements.md](requirements.md), W-1 to W-8. Never while external power is present or unknown |
| Switch-off by button | 7 s hold; ignored until the button has been released once after start |
| Supply after switch-off | P20, amplifier, backlight and LEDs go low, then the latch |
| Bootloader, eFuse, OTP | No eFuse or OTP writes by this code. The full image does replace the bootloader in flash |

In `bringup` nothing watches the battery. Use USB power or supervise the device.
