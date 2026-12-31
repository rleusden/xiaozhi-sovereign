# Decisions

| ID | Decision | Why | Rejected alternatives | Consequence |
|---|---|---|---|---|
| D-01 | TuyaOpen v1.10.0, commit `2022c92`, platform `e324ca0` | Latest stable tag on 29 Dec 2026; the unmodified `your_chat_bot` builds with it | `master`: moves daily | Upgrades are deliberate: change the pin, rebuild, revalidate |
| D-02 | Reuse the SDK's chat components, write a small own application | Same components as `your_chat_bot`; no fork to maintain | Patch `your_chat_bot`: character, pins and app would mix | Upstream changes to the example are not picked up automatically |
| D-03 | Start from board `T5AI_MOJI_1_28` | Closest in the SDK: T5, round 240x240 LCD, speaker, battery | T5AI_BOARD: different LCD bus | Its display driver does not fit; see D-06 |
| D-04 | Board as a folder plus one SDK list entry | Smallest patch, no core file changed | Fork of the SDK | `build.sh` copies the board into the SDK at each build |
| D-05 | Licence only in key-value storage | The SDK otherwise falls back to OTP, which may hold the manufacturer's identity. Its `auth` command can write OTP and prints the AuthKey | SDK licence functions | `build.sh` rejects an image that contains the SDK's OTP licence code |
| D-06 | LCD register values equal to the stock device | They are the panel's electrical settings, also in Tuya's published ST7789P3 example. The SDK defaults differ in gamma and voltages | SDK defaults; guessing | Values are facts about the panel; no stock code was copied |
| D-07 | One button: short press to talk, SDK "one shot" mode | Matches the original device; holding the button switches off, so hold-to-talk is impossible | Wake word, free talk | The device decides when the visitor has finished, so noise can delay the answer. It listens again after each answer |
| D-28 | Short press starts listening, a second one stops it; 7 s hold switches off | Requested by the owner, 30 December 2026. A press of 1.5 to 7 s does nothing, so letting go too early does not start a conversation | 2 s hold | What was said before the second press is dropped, not answered |
| D-08 | Echo cancellation on | The stock firmware uses the same path | Off | If MIC2 is no loopback, speech suffers; one switch turns it off (H-8) |
| D-09 | No amplifier pulses at first | Purpose and timing are not proven | Copy the stock behaviour | Volume may be low until H-7 is answered |
| D-10 | Five short taps remove the pairing | Same as the original device. The SDK example unpairs after three quick restarts, so a crash loop would unpair | Restart counter; key held at start-up, which is how this device switches on | Exactly five; other counts do nothing. Works for anyone who can reach the button |
| D-11 | Warn at 3500 mV, switch off at 3300 mV | Conservative for one Li-ion cell; the device's own limit is unproven | Lower limit, longer run time | Calibrate first (H-9) |
| D-12 | Character packs compiled into the image | Works without a file system; nothing can be missing at run time | Files in flash; download | A new portrait needs a new build. The agent prompt does not |
| D-13 | Neutral placeholder portrait | The character belongs to a rights holder | Draw a look-alike | Add your approved artwork as a private pack |
| D-14 | Updates need approval by MD5 on the serial port | The SDK installs whatever is published. It has no switch for this, so a patch adds a question at the only place where installation starts | Never publish; remove the update code; approve by version number, which does not identify a file | One small SDK patch to carry along. Refused offers are not reported to the cloud |
| D-15 | Own serial console instead of the SDK console | The SDK console cuts long input silently, splits at quotes and echoes | Adapt the SDK console | No line editing; use a terminal with local echo |
| D-16 | PETRA protocol as a separate module with one task | Testable on a PC; one place decides about every event | Handling events in SDK callbacks | About 5 KB of code, only in test images |
| D-17 | `done` after speech, not after text | The device is then really free for the next question | `done` at the end of the text | Text latency follows from the chunks |
| D-18 | `demo` logs warnings and errors only | The SDK logs recognised speech and answers at notice level | Patch the SDK | Diagnose problems with the `petra` image |
| D-19 | Session reset with the SDK's delete and create functions | Supported, and gives new stream numbers, so late answers are dropped | Restart; new pairing | Loses the conversation, nothing else |
| D-20 | No automatic session reset after a failed question | It would hide a loss of context from the test | Reset after each error | PETRA decides |
| D-21 | Restart, not reset, after a failed pairing | The SDK leaves pairing mode and waits for ever; nothing stored needs removing | Restart only the pairing part: no SDK function for it | One restart per failed attempt |
| D-22 | Own log output function | The platform function uses the text as a format string | Filter `%` from texts | None |
| D-23 | Differences from the stock firmware are deliberate | No factory-test network, no UDP service, no power-cycle reset, no credentials in the log | Copy its behaviour | Fewer ways to lose pairing |
| D-24 | Unknown power source counts as external power | Switching off during a demonstration is worse than an empty battery | Switch off when unknown | A fault in the measurement disables the function |
| D-25 | The spoken warning is a computer voice | A clear placeholder that you can replace with the character's voice | Tones | Replace `auto_off.mp3` in your character pack |
| D-26 | Button ignored until its level is measured. **Closed 30 December 2026: high while pressed, button on** | A wrong choice switches the device off by itself | Trust the first test; trust the stock analysis | Use `talk` and `unpair yes` on UART0 meanwhile |
| D-27 | Commands are echoed, PETRA requests and possible keys are not | Readable in a line-based serial monitor; keys stay off the screen | Echo everything | A line with a word of 32 characters or more is hidden |
