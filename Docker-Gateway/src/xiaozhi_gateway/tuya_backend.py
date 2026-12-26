"""Single dedicated Tuya identity. Audio only, no fallback to another provider."""
import asyncio
import os
import ssl
import struct
from array import array
from pathlib import Path
import sys

from .backend import (BackendError, ResponseStarted, ResponseAudio, ResponseDone,
                      UserSpeechStarted, UserSpeechEnded)
from .vad import EnergyVad


def upsample(data):
    """16 to 24 kHz with linear interpolation."""
    samples = array('h', data)
    if sys.byteorder != 'little':
        samples.byteswap()
    result = array('h')
    for i in range(0, len(samples), 2):
        a = samples[i]
        b = samples[min(i+1, len(samples)-1)]
        c = samples[min(i+2, len(samples)-1)]
        result.extend((a, (a+2*b)//3))
        if i+1 < len(samples):
            result.append((2*b+c)//3)
    if sys.byteorder != 'little':
        result.byteswap()
    return result.tobytes()


class TuyaBackend:
    def __init__(self, config, identity):
        allowed = getattr(config, 'allowed_device_id', None)
        self.assigned = bool(allowed and allowed.casefold() == identity.split("\0")[0].casefold())
        self.vad = EnergyVad(threshold=config.vad_threshold, silence_ms=config.vad_silence_ms)
        self.pending = asyncio.Queue()
        self.capturing = False
        self.buf = bytearray()
        self.task = None
        self.generation = 0

    async def open(self):
        if not self.assigned:
            raise BackendError('Tuya requires a dedicated allowed device')
        try:
            self.host = os.environ['TUYA_WORKER_HOST']
            self.port = int(os.getenv('TUYA_WORKER_PORT', '9443'))
            root = Path(os.getenv('TUYA_TLS_DIR', '/run/tuya-tls'))
            self.ctx = ssl.create_default_context(cafile=str(root/'ca.crt'))
            self.ctx.load_cert_chain(root/'gateway.crt', root/'gateway.key')
        except (KeyError, OSError, ValueError):
            raise BackendError('Tuya worker configuration unavailable') from None

    async def start_turn(self, turn, mode):
        await self.cancel(response=True, clear_audio=True)
        self.turn, self.manual = turn, mode == 'manual'
        self.capturing = True
        self.vad.reset()

    async def append_audio(self, pcm16k):
        if not self.capturing:
            return
        if self.manual:
            if len(self.buf)+len(pcm16k) > 960000:
                raise BackendError('Tuya input exceeds 30 seconds')
            self.buf.extend(pcm16k)
            return
        change = self.vad.feed(pcm16k)
        if change == 'start':
            self.emit(UserSpeechStarted())
        elif change == 'end':
            self.emit(UserSpeechEnded())
            await self.end_turn()

    def emit(self, event):
        self.pending.put_nowait((self.generation, event))

    async def end_turn(self):
        if not self.capturing:
            return
        self.capturing = False
        data = bytes(self.buf) if self.manual else self.vad.take_speech()
        self.buf.clear()
        if not data:
            self.emit(ResponseDone(self.turn))
            return
        if len(data)%2 or len(data)>960000:
            raise BackendError('Invalid Tuya input')
        self.task = asyncio.create_task(self.exchange(self.turn, data))

    async def exchange(self, turn, data):
        try:
            async with asyncio.timeout(65):
                r, w = await asyncio.open_connection(self.host, self.port, ssl=self.ctx)
                try:
                    w.write(b'HAR1'+struct.pack('!I', len(data))+data)
                    await w.drain()
                    n, = struct.unpack('!I', await r.readexactly(4))
                    if not 0 < n <= 1920000 or n%2:
                        raise ValueError()
                    audio = await r.readexactly(n)
                finally:
                    w.close()
                self.emit(ResponseStarted(turn))
                self.emit(ResponseAudio(turn, upsample(audio)))
                self.emit(ResponseDone(turn))
        except Exception:
            self.emit(BackendError('Tuya audio exchange failed'))

    async def send_text(self, turn, text):
        # A wake-word event must not upload invented speech.
        self.emit(ResponseDone(turn))

    async def events(self):
        while True:
            gen, item = await self.pending.get()
            if gen != self.generation:
                continue
            if isinstance(item, Exception):
                raise item
            yield item

    async def cancel(self, *, response, clear_audio):
        self.generation += 1
        self.capturing = False
        self.buf.clear()
        if self.task:
            self.task.cancel()
            await asyncio.gather(self.task, return_exceptions=True)
            self.task = None

    async def close(self):
        await self.cancel(response=True, clear_audio=True)
