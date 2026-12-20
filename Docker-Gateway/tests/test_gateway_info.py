import asyncio
import json
import unittest
from dataclasses import replace

from xiaozhi_gateway import __version__
from xiaozhi_gateway.config import Config
from xiaozhi_gateway.http_bootstrap import BootstrapServer


CONFIG = Config(
    bind_host="127.0.0.1",
    bootstrap_port=0,
    websocket_port=0,
    public_ws_url="wss://example.invalid/xiaozhi/ws",
    device_token="test-token",
    openai_api_key="test-key",
    openai_model="realtime-test",
    transcription_model="transcribe-test",
    voice="marin",
    instructions="private test instructions",
    allowed_device_id="PETRA-TEST",
    max_turn_seconds=60,
    max_session_seconds=3300,
    timezone_offset_minutes=0,
    log_level="INFO",
)


class GatewayInfoTests(unittest.IsolatedAsyncioTestCase):
    async def request(self, config=CONFIG, method="GET", token="test-token", device="petra-test"):
        handler = BootstrapServer(config)
        server = await asyncio.start_server(handler.handle, "127.0.0.1", 0)
        async with server:
            port = server.sockets[0].getsockname()[1]
            reader, writer = await asyncio.open_connection("127.0.0.1", port)
            lines = [f"{method} /gateway/info HTTP/1.1", "Host: localhost"]
            if token is not None:
                lines.append(f"Authorization: Bearer {token}")
            if device is not None:
                lines.append(f"Device-Id: {device}")
            writer.write(("\r\n".join(lines) + "\r\n\r\n").encode())
            await writer.drain()
            response = await reader.read()
            writer.close()
            await writer.wait_closed()
        head, body = response.split(b"\r\n\r\n", 1)
        return head, json.loads(body)

    async def test_openai_config_is_explicit_allowlist(self):
        head, body = await self.request()
        self.assertIn(b"200 OK", head)
        self.assertIn(b"Cache-Control: no-store", head)
        self.assertEqual(body, {
            "schema_version": 1,
            "gateway_version": __version__,
            "backend": "openai",
            "model": "realtime-test",
            "stt_model": "transcribe-test",
            "tts_model": None,
            "voice": "marin",
            "voice_source": "configured",
        })

    async def test_missing_wrong_token_and_device_are_rejected(self):
        for token, device in ((None, "petra-test"), ("wrong", "petra-test"),
                              ("test-token", None), ("test-token", "wrong")):
            with self.subTest(token=token, device=device):
                head, body = await self.request(token=token, device=device)
                self.assertIn(b"401", head)
                self.assertEqual(body, {"error": "unauthorized"})

    async def test_non_get_is_rejected(self):
        for method in ("POST", "PUT", "DELETE"):
            head, body = await self.request(method=method)
            self.assertIn(b"405", head)
            self.assertEqual(body, {"error": "method not allowed"})

    async def test_mistral_config_and_runtime_voice_selection(self):
        config = replace(CONFIG, backend="mistral", mistral_model="chat-test",
                         mistral_stt_model="stt-test", mistral_tts_model="tts-test")
        for voice in (None, "preset-test"):
            _, body = await self.request(config=replace(config, mistral_voice_id=voice))
            self.assertEqual(body["backend"], "mistral")
            self.assertEqual(body["model"], "chat-test")
            self.assertEqual(body["stt_model"], "stt-test")
            self.assertEqual(body["tts_model"], "tts-test")
            self.assertEqual(body["voice"], voice)
            self.assertEqual(body["voice_source"], "configured" if voice else "runtime-selection")
            self.assertNotIn("marin", body.values())

    async def test_local_reports_only_known_config(self):
        config = replace(CONFIG, backend="local", ollama_model="local-test")
        _, body = await self.request(config=config)
        self.assertEqual(body["backend"], "local")
        self.assertEqual(body["model"], "local-test")
        for field in ("voice", "stt_model", "tts_model"):
            self.assertIsNone(body[field])
        self.assertEqual(body["voice_source"], "external-service")


if __name__ == "__main__":
    unittest.main()
