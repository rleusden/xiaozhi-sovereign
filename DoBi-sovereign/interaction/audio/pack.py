"""Generate read-only PCM arrays from local recordings during CMake configuration."""
import sys
import wave
from pathlib import Path


def pack(path):
    if not path.exists():
        print(f"Missing {path.name}: serial text only")
        return f"constexpr Clip prompt_{path.stem}{{nullptr, 0}};\n"
    with wave.open(str(path), "rb") as wav:
        count = wav.getnframes()
        if (wav.getframerate(), wav.getnchannels(), wav.getsampwidth()) != (24000, 1, 2):
            raise ValueError(f"{path.name}: expected 24 kHz mono PCM16")
        if not 0 < count <= 240000:
            raise ValueError(f"{path.name}: expected 0 < duration <= 10 seconds")
        data = wav.readframes(count)
        if len(data) != count * 2:
            raise ValueError(f"{path.name}: truncated WAV")
    samples = [str(int.from_bytes(data[i:i+2], "little", signed=True))
               for i in range(0, len(data), 2)]
    rows = [",".join(samples[i:i+32]) for i in range(0, count, 32)]
    return (f"static const int16_t {path.stem}_pcm[] = {{\n" + ",\n".join(rows)
            + f"\n}};\nconstexpr Clip prompt_{path.stem}{{{path.stem}_pcm,{count}}};\n")


if __name__ == "__main__":
    root = Path(__file__).parent
    Path(sys.argv[1]).write_text("".join(pack(root / name) for name in
                                        ("greeting.wav", "wifi.wav", "shutdown.wav", "power_off.wav")))
