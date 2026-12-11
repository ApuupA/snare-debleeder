"""Minimal WAV reader (PCM 16/24/32 int and float32/64), returns (data[frames, ch] float64, sr, info)."""
import struct
import numpy as np


def read_wav(path):
    with open(path, "rb") as f:
        b = f.read()
    assert b[:4] in (b"RIFF", b"RF64") and b[8:12] == b"WAVE", path
    pos, fmt, data, chunks = 12, None, None, []
    while pos + 8 <= len(b):
        cid, size = b[pos:pos + 4], struct.unpack("<I", b[pos + 4:pos + 8])[0]
        chunks.append((cid.decode("latin1"), size))
        body = b[pos + 8:pos + 8 + size]
        if cid == b"fmt ":
            tag, ch, sr, _, align, bits = struct.unpack("<HHIIHH", body[:16])
            if tag == 0xFFFE:
                tag = struct.unpack("<H", body[24:26])[0]
            fmt = (tag, ch, sr, bits)
        elif cid == b"data":
            data = body
        pos += 8 + size + (size & 1)
    tag, ch, sr, bits = fmt
    if tag == 3:
        x = np.frombuffer(data, dtype="<f4" if bits == 32 else "<f8").astype(np.float64)
    elif bits == 16:
        x = np.frombuffer(data, dtype="<i2") / 32768.0
    elif bits == 24:
        u = np.frombuffer(data, dtype=np.uint8).reshape(-1, 3).astype(np.int32)
        v = u[:, 0] | (u[:, 1] << 8) | (u[:, 2] << 16)
        v = np.where(v & 0x800000, v - 0x1000000, v)
        x = v / 8388608.0
    elif bits == 32:
        x = np.frombuffer(data, dtype="<i4") / 2147483648.0
    else:
        raise ValueError(fmt)
    x = x[: len(x) // ch * ch].reshape(-1, ch)
    return x, sr, {"format_tag": tag, "channels": ch, "sr": sr, "bits": bits, "chunks": chunks}
