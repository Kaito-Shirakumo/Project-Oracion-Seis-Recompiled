"""ORAS GARC transformations for the launcher's temporary LayeredFS view."""
import struct
from pathlib import Path
from random import Random


def u32(data, offset):
    return struct.unpack_from('<I', data, offset)[0]


class Archive:
    """Single-member GARC v4 folders as used by the ORAS gameplay tables."""
    def __init__(self, data):
        data_start = u32(data, 16)
        self.header = bytearray(data[:data_start])
        fato = u32(data, 4)
        fatb = fato + u32(data, fato + 4)
        if data[:4] != b'CRAG' or data[fatb:fatb+4] != b'BTAF':
            raise ValueError('Unsupported gameplay archive')
        self.rows = []
        self.files = []
        for i in range(int.from_bytes(data[fato+8:fato+10], 'little')):
            row = fatb + 12 + u32(data, fato + 12 + 4*i)
            mask, start, end, size = struct.unpack_from('<4I', data, row)
            if mask != 1 or size > end-start or end > len(data)-data_start:
                raise ValueError('Unsupported GARC folder')
            self.rows.append(row)
            self.files.append(bytearray(data[data_start+start:data_start+start+size]))

    def pack(self):
        payload = bytearray()
        for row, blob in zip(self.rows, self.files):
            start = len(payload)
            payload.extend(blob)
            payload.extend(b'\xff' * (-len(payload) % 4))
            struct.pack_into('<III', self.header, row+4, start, len(payload), len(blob))
        struct.pack_into('<II', self.header, 20, len(self.header)+len(payload), max(map(len, self.files)))
        struct.pack_into('<I', self.header, len(self.header)-4, len(payload))
        return self.header + payload


def field_items(script, rng):
    start = u32(script, 12)
    if u32(script, 4) != 0x0a0af1e0 or start >= len(script):
        raise ValueError('Unsupported field item script')
    out = bytearray(script[:start])
    # Keep story items, HMs and other special objects in place.
    tm = list(range(328, 420)) + [618, 619, 620] + list(range(690, 695))
    supplies = list(range(2, 54)) + list(range(149, 213))
    eligible = set(tm + supplies)
    cursor = start
    for offset in range(0, u32(script, 20)-start, 4):
        first = cursor
        value = -1 if script[cursor] & 64 else 0
        while True:
            byte = script[cursor]
            value = (value << 7) | (byte & 127)
            cursor += 1
            if byte < 128:
                break
        if offset >= 0xb64 and (offset-0xb64) % 12 == 0 and (value in eligible or 54 <= value < 328):
            new = rng.choice(tm if value in tm else supplies)
            digits = [new & 127]
            while new >= 64:
                new >>= 7
                digits.append(128 | (new & 127))
            out.extend(reversed(digits))
        else:
            out.extend(script[first:cursor])
    struct.pack_into('<I', out, 0, len(out))
    return out + script[u32(script, 0):]


def prepare(seed, read, directory):
    rng = Random(seed)
    # Keep field pickups compatible with existing seed IDs.
    rng.shuffle(list(range(1, 722)))
    scripts = Archive(read('a/0/2/9'))
    scripts.files[39] = field_items(scripts.files[39], rng)
    key = 'a/0/2/9'
    path = Path(directory) / key
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(scripts.pack())
    return {key: path.resolve().as_posix()}
