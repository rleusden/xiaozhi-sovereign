# Gateway configuration metadata for PETRA

`GET /gateway/info` is a read-only endpoint on the existing HTTP bootstrap listener. Expose it through the same HTTPS reverse proxy as OTA, with the appropriate route and access controls. It does not initialize a model or wake a local compute node.

The caller must present the existing gateway device bearer credential and, if an allowlist is configured, the matching Device-Id. Do not send credentials to a different origin or follow redirects. Do not log request headers or credentials. The current OTA bootstrap returns the device token; this endpoint's authorization follows the existing device authorization model and is not an independent administrative security boundary. Protect the OTA/proxy perimeter as appropriate.

Example response for OpenAI (illustrative):

```json
{
  "schema_version": 1,
  "gateway_version": "0.2.0a1",
  "backend": "openai",
  "model": "gpt-realtime-2.1",
  "stt_model": "gpt-4o-mini-transcribe",
  "tts_model": null,
  "voice": "marin",
  "voice_source": "configured"
}
```

Fields describe the effective startup configuration of the gateway process, not independently verified provider-side behaviour. The version is the package version, not a deployment commit identifier. A separate TTS model is not configured for OpenAI Realtime. Mistral returns its configured STT/chat/TTS model names; when a voice is selected dynamically, `voice` is null and `voice_source` is `runtime-selection`. The local backend reports its Ollama model; the separate STT and TTS services may have their own configuration, so these model and voice fields are null. No prompt, user data, token, provider key, host URL, environment dump or device identifier is returned.

- 200: metadata was retrieved.
- 401: missing/wrong credential or device identity.
- 405: method other than GET.

PETRA should capture the response at run start as gateway-reported metadata. Keep it separate from operator declarations such as test condition, agent character and initial memory state. If retrieval fails or a field is null, mark that information unknown; do not silently substitute a user-entered value. The endpoint does not select or change a backend and does not attest that a downstream model or safety mode actually executed a turn. In deployments with multiple gateway instances, session-level metadata is required to establish which instance handled a run.

The endpoint is backward compatible: existing OTA, compute and WebSocket behaviour is unchanged.
