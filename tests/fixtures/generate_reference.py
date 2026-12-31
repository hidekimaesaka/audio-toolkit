"""Generate the small, original stereo PCM fixture used by the tutorial."""
import struct
import wave
from pathlib import Path

path = Path(__file__).with_name("reference_stereo.wav")
frames = [(16384, -16384), (8192, -8192), (0, 0), (-8192, 8192), (-16384, 16384)]
with wave.open(str(path), "wb") as output:
    output.setnchannels(2)
    output.setsampwidth(2)
    output.setframerate(48000)
    output.writeframes(b"".join(struct.pack("<hh", *frame) for frame in frames))
