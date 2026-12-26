import asyncio
import unittest
from types import SimpleNamespace
from unittest.mock import AsyncMock, MagicMock, patch

from xiaozhi_gateway.backend import (
    BackendError, ResponseAudio, ResponseDone, ResponseStarted, create_backend,
)


class TuyaTests(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        config = SimpleNamespace(backend="tuya", allowed_device_id="sample",
                                 vad_threshold=300, vad_silence_ms=800)
        self.backend = create_backend(config, "sample\0client")
        self.addAsyncCleanup(self.backend.close)

    async def test_unassigned(self):
        self.backend.assigned = False
        with self.assertRaises(BackendError):
            await self.backend.open()

    async def test_turn(self):
        backend = self.backend
        backend.host, backend.port, backend.ctx = "worker.invalid", 9443, object()
        reader = asyncio.StreamReader()
        reader.feed_data(bytes.fromhex("00000004 0100 0100"))
        writer = MagicMock()
        writer.drain = AsyncMock()
        with patch("asyncio.open_connection", return_value=(reader, writer)):
            await backend.start_turn(7, "manual")
            await backend.append_audio(bytes(4))
            await backend.end_turn()
            events = backend.events()
            async with asyncio.timeout(2):
                self.assertEqual(await anext(events), ResponseStarted(7))
                self.assertEqual(await anext(events), ResponseAudio(7, b"\x01\x00" * 3))
                self.assertEqual(await anext(events), ResponseDone(7))
        writer.write.assert_called_once_with(b"HAR1" + (4).to_bytes(4, "big") + bytes(4))
        writer.close.assert_called_once()
