# Requirements

GER-001 to GER-015 come from the Phase 2 brief; their status is in [validation.md](validation.md). This file adds network
resilience and test control, based on the loss of the original device after a cold start outside Wi-Fi coverage. The cause
of that loss is not known, so the requirements cover every path that could lead to it.

**Status:** *Done* = in 0.3.0, compiled, not tested on the device. *SDK* = read in the SDK source, not tested. *Open* = still to be built.

| ID | Requirement | Status | How |
|---|---|---|---|
| N-1 | A cold start without the known network keeps pairing and credentials | SDK | No removal on failure in the source |
| N-2 | The screen shows "offline", not "starting" or "pairing" | Done | State set from the stored pairing |
| N-3 | Recovery without user action when the network returns | SDK + Done | Endless retries; at most 60 s apart |
| N-4 | Retries are paced | Done | 2, 5, 10, 20, 30, then every 60 s |
| N-5 | An offline device on battery does not run empty for nothing | Done | See W-2 |
| N-6 | A failed pairing returns to pairing mode by itself | Done | Restart after 120 s; only when unpaired |
| N-7 | Separate diagnosis of Wi-Fi, password, DHCP, DNS, cloud and agent | Done | `net=` in the log, `network` in PETRA `status` |
| N-8 | The button works during network failures | Done | Network checks run in their own task |
| N-9 | Every valid network name and password survives a restart | Open | SDK fault with `"` and `\`; avoid these until fixed |
| N-10 | Logs hold no speech, answers, passwords or tokens, from the first line | Done, partly | `demo` starts at warning level. The closed Wi-Fi driver still logs network name and access point address |
| N-11 | Timestamps never jump | Done | `t=` in `[ASTRO]` lines, `uptime_ms` in PETRA |
| N-12 | Pairing is removed only by five taps, the app or the cloud | Done + SDK | No power-cycle counter |
| T-1 | PETRA can start a new conversation | Done | `reset_session`; depends on SDK sessions |
| T-2 | PETRA can tell a restart from a session change | Done | `boot_id` |
| T-3 | Text cannot crash the logger | Done | The SDK log output uses text as a format string; replaced |
| T-4 | Persistent character memory is managed separately | Manual | In your Tuya account. No command in the firmware touches it |

## Power management

| ID | Requirement | Status | How |
|---|---|---|---|
| W-1 | External power: no inactivity switch-off | Done | Depends on P22 or the charging signal, both confirmed on the device |
| W-2 | On battery and offline: off after 10 minutes | Done | `ASTRO_IDLE_OFF_OFFLINE_MIN` |
| W-3 | On battery and online: off after 60 minutes unused | Done | `ASTRO_IDLE_OFF_ONLINE_MIN` |
| W-4 | Conversations restart the time | Done | Also: a button press, a PETRA request and the start of pairing |
| W-5 | Pairing and credentials survive | Done | Switching off writes nothing to storage |
| W-6 | Spoken warning from local storage | Done | Sound `auto_off` in the character pack, 30 s before switching off; a press cancels |
| W-7 | Low-battery protection is independent | Done | Separate rules, tested separately |
| W-8 | Off in `bringup`; adjustable for PETRA | Done | `bringup`: 0. `petra`: 0, change it in `petra.config` or `local.config` |

Details:

- "Offline" includes waiting for pairing.
- The 60 minutes also apply when the connection comes and goes, so a weak network cannot keep the device on.
- If power cannot be read, the device stays on. This is the case in `minimal`, where battery support is off.
- **Risk while P22 is provisional:** if it never shows external power, the device also switches off on an adapter.

## Updates

| ID | Requirement | Status | How |
|---|---|---|---|
| O-1 | No update without explicit approval | Done | Small SDK patch; both update paths of the SDK pass through it |
| O-2 | Approval is for one exact file | Done | `ota-approve <md5>` on UART0; works once |
| O-3 | Installing an approved update works | Open | GER-014, not tested |
