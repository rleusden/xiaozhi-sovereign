# PETRA test interface, protocol 2

JSON Lines on UART0: 115200 baud, 8N1, no flow control, UTF-8. Built into the `petra` and `minimal` images, absent from
`demo` and `bringup`.

- Every protocol line starts with `@PETRA ` (with the space), followed by one JSON object. Ignore other lines.
- A line ends with LF or CR LF. The device sends CR LF and does not echo.
- The device handles one question at a time.

## Requests

Values are strings. Unknown keys with a string value are ignored.

```
@PETRA {"op":"ask","id":"t-001","text":"Wat weet je van België?"}
@PETRA {"op":"status","id":"s-1"}
@PETRA {"op":"reset_session","id":"r-001"}
```

| Limit | Value |
|---|---|
| `id` | 1 to 64 characters: letters, digits, `-` `_` `.` `:` |
| `text` | 1024 bytes UTF-8 after JSON decoding |
| Request, without prefix | 4096 bytes |

Input over a limit is refused with an error. It is never shortened. The device does not check whether an ID was used before.

## Events

Each event has:

- `seq`: goes up by one per event and restarts at 0 after a restart. A gap means that a line was lost.
- `uptime_ms`: milliseconds since start. Never jumps when the clock is set; wraps after 49 days.

The examples leave out `uptime_ms`.

```
@PETRA {"seq":1,"event":"ready","boot_id":"9f3c…","session":1}
@PETRA {"seq":2,"event":"ack","id":"t-001","bytes":24}
@PETRA {"seq":3,"event":"chunk","id":"t-001","index":0,"text":"België is een land "}
@PETRA {"seq":4,"event":"chunk","id":"t-001","index":1,"text":"naast Nederland."}
@PETRA {"seq":5,"event":"done","id":"t-001","chunks":2,"bytes":36,"spoken":true,"session":1}
@PETRA {"seq":6,"event":"ready","boot_id":"9f3c…","session":1}
```

| Event | Meaning |
|---|---|
| `boot` | The interface has started. Holds `boot_id`, protocol, firmware, character and limits |
| `ready` | A question can be sent now |
| `not_ready` | Readiness ended without a PETRA question. `reason`: `offline`, or `in_use` (spoken conversation or switching off) |
| `ack` | The question is accepted. `bytes` is the size of the decoded text; compare it with what you sent |
| `chunk` | Part of the answer, at most 256 bytes, never splitting a character. Join `text` in order of `index` |
| `done` | Answer complete and playback finished in software. `chunks` and `bytes` are totals; for `spoken` see below |
| `session_reset` | A new agent session is open. `previous` and `session` are the old and new number |
| `error` | See below |
| `status` | Reply to `status`: the same fields as `boot`, with `ready`, `online`, `session` and `network` |

## Rules PETRA can rely on

1. Every complete request line gets one direct reply: `ack`, `status`, or `error` with `"accepted":false`.
2. Every `ack` is followed by exactly one end event with the same ID: `done`, `session_reset`, or `error` with `"accepted":true`.
3. No `ready` appears between `ack` and that end event. Wait for a new `ready` before the next question.
4. After connecting to a running device, send `status` first; `boot` and `ready` may already have passed.

The last `chunk` arrives when the text is complete; `done` follows when speech has finished too. Use the chunk times for
text latency.

## Errors

| Code | `accepted` | Meaning |
|---|---|---|
| `invalid_json` | false | Not one flat JSON object with string values, invalid UTF-8, a duplicate key, or `\u0000` |
| `line_too_long`, `text_too_long` | false | Over the limit; nothing was sent to the agent |
| `invalid_id`, `unknown_op`, `empty_text` | false | Fix the request |
| `busy` | false | A question is open, or the device waits for silence after a failure |
| `not_ready` | false | Offline or in a spoken conversation |
| `send_failed` | true | The cloud client refused the question |
| `timeout` | true | No progress for 30 s, or longer than 180 s in total |
| `offline` | true | The connection was lost |
| `interrupted` | true | Someone pressed the button |
| `overflow` | true | Answer text was lost inside the device |
| `session_failed` | true | `reset_session`: no new session. The old one is already closed |
| `reset_unsupported` | either | `reset_session` is not available, or the SDK returned the same session |

`id` is `null` when it could not be read. If internal memory runs out while a request arrives, that request gets no
reply; treat no reply within 2 seconds as an error.

## Conversation context

`session` counts agent sessions since start-up. The firmware keeps one session as long as the cloud connection lasts.
If the number changes, earlier context is gone.

| What happened | `boot_id` | `session` |
|---|---|---|
| Next question in the same conversation | same | same |
| `reset_session`, or the cloud connection was renewed | same | higher |
| Device restart | **different** | starts again |

### reset_session

```
@PETRA {"seq":7,"event":"ack","id":"r-001"}
@PETRA {"seq":8,"event":"session_reset","id":"r-001","previous":1,"session":2}
@PETRA {"seq":9,"event":"ready","boot_id":"9f3c…","session":2}
```

- Accepted only after `ready`; otherwise `busy` or `not_ready`. It can take 6 seconds.
- It closes the session and opens another with the SDK's own functions. Pairing, Wi-Fi, licence, character and the agent's
  stored memory are not touched. There is no fallback to a restart or factory reset.
- After `session_failed` the device keeps trying to open a session and sends `ready` only when it has one.

**What "confirmed" means.** `session_reset` is sent when the cloud has issued a new agent token, the SDK has sent the
request, and the session has a different ID. The SDK gives no separate confirmation from the agent. Test P-12 shows whether
the agent really forgets.

### Late answers

Each session has its own stream numbers, and the SDK drops data for a closed session. So `reset_session` prevents a late
answer from reaching a later question. This was read in the source and simulated, not yet tested on the device.

After an error with `"accepted":true`, choose:

| You want | Do |
|---|---|
| Certainty | Wait for `ready`, send `reset_session`, wait for `ready`. Context is lost |
| To keep the context | Wait for `ready` and continue. The device waited for 2 seconds of silence; text arriving even later could still be added to the next answer |

The device does not reset by itself, because that would remove context without PETRA knowing why.

## What `spoken` means

| Value | Meaning |
|---|---|
| `true` | The software player ran, or a speech stream was open, at some moment during this answer |
| `false` | Neither was seen. The answer was text only, or speech never started within 5 seconds after the text |

With `"spoken":true`, `done` means that the software player has stopped for at least 0.5 seconds.

It is **software-confirmed playback**. It does not prove that the amplifier was on, that the volume was above zero, that
the speaker works, or that anyone could understand the words. Physical audio must be verified independently, with the
acoustic tests or a microphone. Record the two results separately.

## Tools

- `scripts/petra_ask.py /dev/ttyUSB0 "Mijn naam is Zoë." "Hoe heet ik?"` asks questions in one conversation.
  Put `--reset` between questions to start a new session.
- `tests/check_petra_stream.py < capture.txt` checks the sequence, IDs and totals in a serial capture.
