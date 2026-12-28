"""Exercise the B97 release verifier on private buffers derived from a source build."""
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


def reject(name, data, **archive):
    try:
        verify(data, **archive)
    except ValueError as exc:
        print(f'Rejected {name} ({exc})')
        return
    raise SystemExit(f'Invalid image accepted: {name}')


def check(package):
    data = package.read_bytes()
    verify(data)
    reject('B97 as B96', data, legacy_b96=True)
    reject('B97 as B94', data, legacy_b94=True)
    reject('B97 as B71b', data, legacy_b71b=True)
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
        ('chart diagnostics', ARC, data.index(b'Chart retries') - ARC),
        ('B97 identifier', ARC, data.index(b'Classic B97-log pursuit') - ARC),
    ]:
        changed = bytearray(data)
        changed[child + offset] ^= 1
        recalculate(changed, child)
        recalculate(changed, 0)
        reject(name, changed)
        if name == 'A3000 payload':
            reject('changed A3000 in source rebuild', changed, source_rebuild=True)
    # Release checks require the whole package hash, even for valid headers and CRCs.
    changed = bytearray(data)
    changed[5000] ^= 1
    recalculate(changed, 4096)
    recalculate(changed, 0)
    reject('changed BBC code', changed)
    verify(changed, source_rebuild=True)  # separate developer mode


if __name__ == '__main__':
    check(Path(sys.argv[1]))
