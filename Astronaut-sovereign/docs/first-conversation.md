# First Dutch conversation

Image `minimal`, with LCD, LED face and, from 0.5.13, the button. Everything goes through UART0 in the Arduino Serial Monitor at 115200 baud, line
ending "Newline" or "Both NL & CR".

## Result, 30 December 2026

Original TAIKONGREN, pairing in the Smart Life app over Bluetooth, purchased TuyaOpen AI licence, own product. By the owner.

| Step | Result |
|---|---|
| Pairing and activation | **Works.** By the uptime the device had been running since 18:44:24, so this was 0.5.10 |
| `net` | `ready` |
| `ask` over PETRA, Dutch question | **Works:** `ack`, 5 chunks, `done`, `ready`; 297 bytes, as counted; `spoken` true |
| Time to the first text / to `done` | 1.1 s / 22.5 s, the second includes speaking |
| `talk`, spoken question | **Works.** "Hoe laat is het in Den Haag" understood word for word, right time in the answer (20:30) |
| Follow-up question | A question about an earlier subject was answered in context (chat history in the app) |
| Loudness, distance, sound in the closed housing | Not reported yet |

Observation: one answer contained an English phrase ("Same time zone as"). To be solved in the agent prompt, not in the firmware.
The app keeps the full text of conversations until "Clear all".

The failed attempts with 0.5.8 and 0.5.9 are not explained: the phone was gone after 2.4 s. Distance to the phone and conditions
differed, and the licence was the same.

## Before you start

| # | Needed | Who |
|---|---|---|
| 1 | Product created on the Tuya platform, with product ID | You |
| 2 | Agent for this product: Dutch, a voice, prompt from `assets/agent/prompt-template.nl.md`, published | You |
| 3 | One of your two licences (UUID and AuthKey) | You |
| 4 | 2.4 GHz network; name and password without `"` or `\` | You |
| 5 | Adapter or charge-only cable; no USB data cable to a PC | You |

The LCD may stay disconnected. The display bus only sends; nothing waits for an answer from the panel. This was checked in the source.

## Steps

1. Put the product ID in `app/config/local.config` and run `scripts/build.sh minimal`. Flash it.
2. Type `auth-read`. Expected: `No licence stored.`
3. Type `auth <uuid> <authkey>`. The command is not shown on the screen. Expected: `Authorization write succeeds. Restart the device.`
4. Restart and type `net`. Expected: `net: unpaired`.
5. Pair with the Tuya Smart or Smart Life app. Type `net` a few times until it says `ready`.
6. Type a question: `@PETRA {"op":"ask","id":"t1","text":"Wie ben jij?"}`
   Expected: `ack`, one or more `chunk` lines in Dutch, a spoken answer, then `done`.
7. Type `talk`, wait for `talk: speak now`, and ask something aloud. Listening ends after 30 seconds without speech.

## If pairing stops

From 0.5.9 the test images show the pairing steps by themselves, as lines that start with `pair:`. They contain no key, token or
Wi-Fi data. Finding the device in the app proves the product ID and UUID only; the AuthKey is used for the first time after step 2.

| Last line | Look at |
|---|---|
| 1 | The app never connected: phone permissions, distance |
| 2, then a time-out or disconnect | The app stopped by itself: licence and product may not belong together |
| "cannot be decoded" | Enter the AuthKey again |
| 4 | The Wi-Fi details did not arrive; try again, or use the AP mode |
| 6 | Wi-Fi; type `net` |
| 7 and "cloud says" | The reason from Tuya |

## If it stops

| `net` says | Look at |
|---|---|
| `unpaired` for more than 2 minutes after pairing | The app; whether the licence and product belong together |
| `wifi_no_ap` | 2.4 GHz switched on, network name, distance |
| `wifi_password` | Password |
| `wifi_failed` | Signal; blocked devices in the access point. Try a phone hotspot |
| `dhcp`, `dns` | The router |
| `cloud` | Licence type, product ID, firewall |
| `agent` | Agent published and linked to this product |
| `ready`, but no answer | The `error` line from step 6 |

After a failed pairing the device restarts by itself after 2 minutes and can be paired again. `unpair yes` removes a pairing.

## Not needed for this step

LCD, LED face, ambient light, button level, battery calibration, updates.
