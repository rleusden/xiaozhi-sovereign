# First Dutch conversation

Image `minimal`, without LCD, LED face or button. Everything goes through UART0 in the Arduino Serial Monitor at 115200 baud, line
ending "Newline" or "Both NL & CR".

## Before you start

New account? Follow the [Tuya Developer Platform walkthrough](tuya-platform.md) first.

| # | Needed | Who |
|---|---|---|
| 1 | Product created on the Tuya platform, with product ID | You |
| 2 | Agent for this product: Dutch, a voice, prompt from `assets/agent/prompt-template.nl.md`, published | You |
| 3 | One TuyaOpen AI licence for your product (UUID and AuthKey) | You |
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
