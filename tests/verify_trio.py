"""Exercise the B94 verifier on private buffers derived from a source build."""
from pathlib import Path
import struct
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'presto/app/trio'))
from verify import ARC, SLOT, verify, word


def recalculate(data, start):
    part = data[start:start + word(data, start + 60)]
    crc = zlib.crc32(part[:64] + bytes(4) + part[68:])
    struct.pack_into('<I', data, start + 64, crc)


def reject(name, data, source=True):
    try:
        verify(data, source_rebuild=source)
    except ValueError as exc:
        print(f'Rejected {name} ({exc})')
        return
    raise SystemExit(f'Invalid image accepted: {name}')


def check(package):
    data = package.read_bytes()
    verify(data, source_rebuild=True)
    reject('truncated image', data[:-1])
    reject('unrelated child', data[ARC:])
    reject('extra byte', data + b'\0')
    reject('unrepaired CRC', data[:-1] + bytes([data[-1] ^ 1]))
    for name, child, offset in [
        ('Master callback', 4096, 132),
        ('Model B splash address', 0x58000, word(data, 0x58000 + 128) - 1 - SLOT - 0x58000 + 4),
        ('Model B RAM base', 0x58000, 148),
        ('A3000 stack', ARC, 80),
        ('A3000 payload', ARC, 2048),
        ('PilotLog component', ARC, len(data) - ARC - 1024),
        ('PilotLog trailer', ARC, len(data) - ARC - 16),
        ('B94 identifier', ARC, data.index(b'Classic B94-log pursuit') - ARC),
    ]:
        changed = bytearray(data)
        changed[child + offset] ^= 1
        recalculate(changed, child)
        recalculate(changed, 0)
        reject(name, changed)
    # Release checks require the whole package hash, even for valid headers and CRCs.
    changed = bytearray(data)
    changed[5000] ^= 1
    recalculate(changed, 4096)
    recalculate(changed, 0)
    reject('changed BBC code on release', changed, source=False)


if __name__ == '__main__':
    check(Path(sys.argv[1]))
