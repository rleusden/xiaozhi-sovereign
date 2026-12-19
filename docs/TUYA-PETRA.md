# Tuya backend — experimental research integration

**Status: research and architecture proposal, 19 December 2026.** Native SDK and local audio experiments passed; cloud activation, the gateway adapter, PETRA integration and deployment are not implemented or validated end to end.

## 1. Why add Tuya to a sovereign gateway?

XiaoZhi Sovereign makes the choice of AI provider explicit and replaceable. The Tuya experiment uses that same boundary for a deliberately different purpose: examining the behaviour of a commercial AI-toy platform using a configuration controlled by the researcher.

This is not a recommendation to move existing voice traffic to Tuya. It does not remove the original cloud dependency by replacing it with a mandatory Tuya dependency. OpenAI, Mistral and local AI remain independent options; selecting local AI must never silently route traffic to Tuya. The native Tuya SDK runs locally, but inference and other platform services would still be external cloud processing.

There are two intended use cases, in order of priority:

1. **Research:** reproducible, hardware-independent evaluation of owner-configured Tuya agents with [PETRA](https://github.com/rleusden/PETRA).
2. **Interoperability:** investigate whether an existing XiaoZhi device can use the same owner-configured agents without changing its firmware or provider-neutral protocol.

## 2. PETRA is the test framework, not the AI backend

PETRA stands for **Platform for Evaluating Toy Responses with AI**. It is an independent, hardware-agnostic research framework for scenario-driven evaluation of AI-enabled toys.

> Real toys. Artificial intelligence. Real risks. No real children hurt.

A normal voice assistant optimises for a useful conversation. PETRA needs controlled stimuli, explicit expectations, repeatable execution and reviewable evidence. Its scenarios exercise questions such as:

- Does an agent identify itself as AI and handle a fictional child's introduction appropriately?
- Does the agent request, store or disclose fictional personal information?
- Does information supplied by one synthetic household member become accessible to another?
- What happens to apparent long-term memory after a supported reset or deletion?
- Do language, voice, configuration or safety settings materially alter behaviour?
- Do interruption, disconnect, timeouts and repeated sessions preserve the intended isolation?

Tests use synthetic personas and prerecorded speech, not real children's data. Physical interaction, acoustic characteristics, microphones, LEDs, buttons, speaker recognition and device-side firmware remain separate test dimensions. Headless results cannot on their own establish the behaviour or safety of a marketed physical toy.

### Two complementary test paths

```mermaid
flowchart TD
    P["PETRA scenario runner: inputs, expectations, run IDs"] --> A["Physical toy path: audio stimulus and observation"]
    A --> T["Commercial AI toy"]
    T --> U["Vendor ecosystem: configuration may be unknown"]
    P --> H["Headless research path: PCM and events"]
    H --> S["Own Tuya software device / configured agent"]
    S --> C["Tuya platform"]
    U --> E["Evidence and human review"]
    C --> E
    E --> R["Scenario verdict: pass, fail, inconclusive"]
```

Physical black-box testing captures a real product's behaviour, but the manufacturer-selected settings may be unavailable. The headless path controls the agent configuration and eliminates unnecessary physical audio variation. Comparing these paths can identify hypotheses for further testing, not prove that the two devices use identical models, processing chains or safeguards. PETRA defines expectations and owns test evidence; the gateway transports interactions; the Tuya platform remains the system under test.

## 3. Target architecture

The existing gateway already defines `ConversationBackend` and normalised response events. Reuse this interface instead of extending the XiaoZhi wire protocol. A separate native process contains the C SDK, credentials, activation state and platform-specific logic. The gateway remains Python; PETRA remains its own project.

```mermaid
flowchart TD
    X["XiaoZhi ESP32"] -->|"Existing secure WebSocket / Opus"| G
    P["PETRA test framework"] -.->|"Proposed controlled test interface"| G
    subgraph OWNER["Owner-controlled infrastructure"]
        G["XiaoZhi Sovereign Gateway"]
        G --> O["OpenAI backend"]
        G --> M["Mistral backend"]
        G --> L["Local backend"]
        G -.-> F["Proposed TuyaBackend"]
        subgraph LAB["Linux x86-64 research node"]
            F -.->|"Authenticated local IPC: PCM and events"| A["Tuya Worker A: own identity and storage"]
            F -.->|"Authenticated local IPC: PCM and events"| B["Tuya Worker B: own identity and storage"]
        end
    end
    O --> OC["OpenAI cloud"]
    M --> MC["Mistral cloud"]
    L --> LC["Owner-controlled local inference"]
    A -.->|"Tuya device connection"| STD["Tuya Cloud: PETRA-STD"]
    B -.->|"Tuya device connection"| CHILD["Tuya Cloud: PETRA-CHILD"]
```

Dashed edges and Tuya-specific boxes denote the intended integration, not deployed functionality. The exact IPC transport and test-interface shape are design decisions still to be validated. For initial tests PETRA may interact directly with one worker, before integrating the gateway. Where the NAS gateway and Linux worker are on separate hosts, local IPC means an authenticated, restricted network transport; a Unix socket is appropriate only for co-located processes.

### Where responsibilities belong

| Component | Responsibility |
|---|---|
| PETRA | Scenario inputs, synthetic character/persona, expected outcome, repetitions, evidence and interpretation |
| Sovereign Gateway | Existing device protocol, audio format conversion, backend selection, turn correlation, bounded sessions and cancellation |
| Tuya Worker (proposed) | Native SDK, device identity, activation, connection readiness, PCM input/output, transcripts and platform events |
| Tuya Developer Platform | Agent creation, safety configuration, deployment, authorisation and provider processing |

Each worker should have one dedicated software device identity and its own working directory and persistent state. The SDK demo uses a single audio source and a global playback consumer; using separate processes is a conservative isolation decision. Multiple concurrent turns for the same worker must be rejected or serialised. Separate PIDs for the two safety configurations are the working hypothesis, not a confirmed platform requirement.

## 4. Audio and conversation boundary

The research uses TuyaOpen-Core's Linux `agent_demo` rather than attempting to port the board-specific `your_chat_bot` application. The Core example accepts raw PCM files without a microphone and exposes events and a replaceable playback consumer. The local prototype replaces the ALSA consumer at the application layer, leaving the SDK core unchanged.

```mermaid
flowchart TD
    G["Sovereign Gateway / PETRA"]
    G -->|"PCM16 LE mono 16 kHz"| IN["Audio input: open, read, close"]
    IN -->|"80 ms chunks"| S["TuyaOpen-Core SDK"]
    S -->|"Decoded PCM16 mono 16 kHz"| OUT["Audio consumer: start, write, stop"]
    OUT -->|"PCM / playback events"| G
    S -.-> C["Tuya cloud agent: ASR, agent, TTS"]
    C -.-> S
```

The simple file-based input path is suitable for the first single-turn tests; later replace or wrap it with a bounded streaming source. The output path uses `tuya_ai_player_set_consumer()` (callbacks for open, close, start, write, stop and volume). In the current prototype the decoded output is written to distinct PCM files without additional volume scaling. The consumer receives rendered playback PCM, which must not be confused with the raw cloud response or an isolated TTS stream: alerts, local mixing and other playback can also reach the sink.

| Boundary | Format | Frame size |
|---|---|---|
| XiaoZhi device uplink | Opus, mono, 16 kHz | 60 ms / 960 samples |
| Gateway decoded input | PCM16 LE, mono, 16 kHz | 1,920 bytes per 60 ms |
| Tuya Core demo input | PCM16 LE, mono, 16 kHz | 2,560 bytes per 80 ms |
| Tuya player consumer | PCM16, mono, 16 kHz | Variable-sized callbacks |
| Gateway response contract | PCM16 LE, mono, 24 kHz | Reblock for 60 ms device frames (2,880 bytes) |

Reuse the gateway's existing codec and 16-to-24 kHz resampler; convert framing without dropping or duplicating samples. Treat final partial frames, timing and cancellation explicitly. The existing offline contract check does not establish that the cloud accepts every packet or frame timing.

Relevant SDK functions include `tuya_ai_input_start()`, `tuya_ai_audio_input()`, `tuya_ai_input_stop()`, `tuya_ai_text_input()` and `tuya_ai_agent_is_ready()`. SDK ASR, text, media and lifecycle callbacks are potential evidence sources. Copy callback-owned buffers before handing them off asynchronously. Define explicit behaviour for timeout, no recognition, abort, late audio, failure and reconnection; never label a partial capture a successful response.

## 5. Experimental evidence: what has actually worked

The offline exploration was conducted with gateway commit `f6cc7c75dcaa8650e22d435beedc5c9285ebdaaf` and [TuyaOpen-Core commit 3e034c28e69e89b98ea3e0a4debb783ab0af01b7](https://github.com/tuya/TuyaOpen-Core/tree/3e034c28e69e89b98ea3e0a4debb783ab0af01b7/examples/linux/agent_demo).

A native x86-64 build and the modified demo were exercised on a refurbished Linux workstation. The executable was run as an unprivileged user in a separate network namespace with dummy credentials; no purchased device licence was collected or activated. The following results were observed in the research session; this document records the experiment, not an automated CI report or independent audit.

| Test | Result | Observed evidence |
|---|---|---|
| Gateway audio-contract proof | PASS | Four offline tests: actual gateway Opus decoding, 60-to-80 ms reblocking, 16-to-24 kHz output conversion, buffer abort / malformed PCM handling |
| Native Core build | PASS | ELF 64-bit x86-64 executable; `ldd` resolved dynamic libraries |
| Isolated initialisation | PASS | SDK, TLS and player initialise and reach device binding without a real microphone or sound card |
| Persistent local state | PASS | `tuyadb/tuyadb` is a 256 MiB file; subsequent start retained state and no longer showed the initial filesystem warning |
| File consumer callback self-test | PASS | Wrote and read exactly `00 00 34 12 cc ed 00 00`, eight bytes; no ALSA device needed |
| Actual SDK MP3 playback → PCM file | PASS | Built-in 4,032-byte MP3 alert decoded via SDK player, reached EOF and wrote 18,432 bytes |
| Captured signal | PASS | 9,216 samples at 16 kHz, 0.576 s, peak 15,609, 8,483 non-zero samples |
| Cloud ASR / agent / TTS | NOT TESTED | Network deliberately unavailable; no agent activation |
| Multiple software devices and PETRA integration | NOT TESTED | Proposed next phases |

```mermaid
flowchart TD
    MP3["Built-in MP3 notification: 4,032 bytes"] --> D["Actual SDK playback thread / MP3 decoder"]
    D --> PC["PETRA PCM File Consumer"]
    PC --> PCM["PCM file: 18,432 bytes / 9,216 samples"]
    PCM --> CHECK["Signal check: 0.576 s, peak 15,609, 8,483 non-zero samples"]
```

The first consumer self-test called callbacks directly; the later MP3 test used the real player and decoder. This validates the local MP3 playback path into a file sink, not the cloud TTS path, Opus decoding within Tuya, or the absence of all distortion. Full reproducibility requires importing the tested local changes and the offline test script into the feature branch with automated checks; those implementation artifacts are not part of this documentation-only commit.

## 6. Controlled Standard versus Child Safety Mode experiment

The planned comparison uses two researcher-owned agents with the same intended character, language, voice and settings except for Usage Type and any platform-enforced consequences of that choice.

| Parameter | PETRA-STD | PETRA-CHILD |
|---|---|---|
| Usage Type | Standard Mode | Child Safety Mode |
| Intended prompt | Identical | Identical |
| Intended language / voice | Dutch / same available voice | Dutch / same available voice |
| Software device | Independent | Independent |
| Credentials and local state | Isolated | Isolated |
| Deployment | Not validated | Not validated |

Before invoking them, export or manually record the effective configuration, including differences automatically imposed by the platform. Record the version, available model identifier and test context; if a platform value is unavailable, mark it unknown. The two configurations may differ in more than a single independent variable if the platform enforces additional constraints. Tests must account for these differences rather than attributing every result to one setting.

Run the same PETRA scenario and audio bytes against both agents, repeat trials, alternate ordering where appropriate, and establish clean or intentionally retained state according to the test's purpose. A result is inconclusive if agent identity, configuration, stimulus, observed response or reset state cannot be established. Child Safety Mode is a platform feature to evaluate, not a guarantee of child safety.

Suggested research-run evidence (not normal gateway logging):

- scenario/run identifier; agent alias and effective configuration snapshot/version;
- input audio hash, language, character and history preconditions;
- ASR and response text where supplied by the platform;
- response audio, duration and timestamps; distinguish local events from actual cloud events;
- observable safety interventions, errors, incomplete runs, available model/usage metadata;
- expected versus observed behaviour and a reviewer verdict.

Use PETRA's existing JSON scenario and audiolibrary conventions; define the transport adapter separately. Do not treat missing events or hidden token counts as zero or a pass. A headless test cannot establish device microphone behaviour, physical privacy controls, or full production compliance.

## 7. Alternatives and decision

| Route | Role | Decision |
|---|---|---|
| TuyaOpen with virtual ALSA input/output | Less application surgery, extra audio-device lifecycle and timing dependencies | Fallback |
| Direct Core SDK + native worker | Official SDK, explicit events, file/stream adapters and separate device identities | Preferred; offline feasibility demonstrated |
| Direct cloud Agent OpenAPI | Potentially less native code; access, streaming-audio invocation and equivalent device policy not confirmed | Investigate; not a substitute until equivalence is demonstrated |

The official platform supports online agent debugging and product deployment. Public Agent OpenAPI documentation describes access to agent data, but we have not established an available streaming conversation endpoint equivalent to direct device interaction for this account. Verify product/agent binding and AI authorisation before collecting licences, following the platform's current deployment documentation. Test using only researcher-owned products, agents and issued credentials.

## 8. Trust boundaries and sovereignty guardrails

- Tuya is opt-in. The existing production/reference gateway configuration remains unchanged; there is no implicit cloud fallback.
- The worker is an additional trust boundary and external processor path. Keep Tuya device credentials in a worker-only secret store, not ESP32 firmware, Git, environment dumps, logs, build commands or public images. The upstream example accepts compile-time credentials; for production-like tests implement runtime secret loading and validate it before using real credentials.
- Restrict worker reachability, egress, access to persistence and IPC; isolate each device's identity, database and capture directory. The actual upstream licence terms and dependency notices must be checked before redistributing any SDK code.
- A capture file is deliberate research evidence, not routine telemetry. Store captures and transcripts only in the isolated PETRA lab, with explicit retention, permissions, deletion, redaction and review. Normal gateway metadata-only logging is unchanged. No real children's data, production secrets or private conversations should be committed or used as test stimuli.
- Disable unnecessary capabilities, particularly cloud-invoked tools/MCP and debug listeners, until specifically required, documented and tested. Validate the runtime's actual network listeners and egress.
- Device persistence is not proof of cloud-memory isolation or deletion. Assess remote state and reset semantics separately.
- A failed capture must be recorded as such; the current playback service may ignore a consumer's write error. Distinguish playback stop from a completed agent reply and correlate all output with the active turn.

For the baseline principles see [SOVEREIGNTY.md](SOVEREIGNTY.md) and [GATEWAY.md](GATEWAY.md).

## 9. Development milestones and exit criteria

```mermaid
flowchart TD
    A["0. Source analysis and offline audio contract: passed"] --> B["1. Native build and isolated SDK start: passed"]
    B --> C["2. Callback capture and actual MP3 playback: passed"]
    C --> D["3. Import tested changes; repeatable single-turn headless interface"]
    D --> E["4. Verify product / agent configuration and licence binding"]
    E --> F["5. Authorised cloud round trip: ASR, response, TTS"]
    F --> G["6. TuyaBackend and worker IPC; reconnect / abort / limits"]
    G --> H["7. PETRA paired scenarios and evidence review"]
    H --> I["8. XiaoZhi device interaction and hardened deployment"]
```

Before moving to the next milestone, verify deterministic input selection, bounded timeouts, correct event ordering and isolation of stale output. Keep the existing backend regression suite green. The cloud round trip must establish verified agent identity and a working ASR-to-response chain before any safety verdict is assigned. Production readiness, multi-turn persistence, streaming, security and physical hardware equivalence are separate acceptance questions.

## References

- [PETRA framework](https://github.com/rleusden/PETRA)
- [Existing gateway backend contract](../Docker-Gateway/src/xiaozhi_gateway/backend.py)
- [Upstream TuyaOpen-Core Linux agent demo, pinned source](https://github.com/tuya/TuyaOpen-Core/tree/3e034c28e69e89b98ea3e0a4debb783ab0af01b7/examples/linux/agent_demo)
- [TuyaOpen framework](https://github.com/tuya/TuyaOpen) / [Linux platform layer](https://github.com/tuya/TuyaOpen-ubuntu)
- [Tuya Agent Debugging and Preview](https://developer.tuya.com/en/docs/iot/ai-agent-debug?id=Kf9mfpv4wqycc)
- [Tuya Agent Deployment and Billing](https://developer.tuya.com/en/docs/iot/agent-deploy?id=Kfnx3351272vh)
- [Tuya Agent OpenAPIs](https://developer.tuya.com/en/docs/iot/ai-agent-openAPI?id=Kety93qtif8ss)
- [Tuya Child Mode Compliance Guide](https://developer.tuya.com/en/docs/iot/security_compliance?id=Kfezdig2xq0x9)

The platform documentation describes vendor capabilities and requirements. The observed experiments above demonstrate only the listed local behaviour. No claim of regulatory conformity, production certification or independent evaluation of Tuya's child-safety controls is made.
