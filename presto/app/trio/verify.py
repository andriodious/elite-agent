"""Check the standalone shared plugin, including its A3000 reader and splash."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
import struct
import sys
import zlib

SLOT = 0x10e00000
ARC = 0xa8000
HEADER = 152
B97 = '12bec221ec2b104e71aa89c33a3d5acd58b36d0edcb57f88e1e35eacab193f5a'
B97_ARC = '24e92fd82ba67dca9893a53232e597f7fb3ed3ebbb933e16d7ae5939a52b9eb6'
B97_SIZE = 882768
B96 = '47703004fa2e4cc0e2a46f2a747ce569e8b41c42958252f042297d770c3dd52e'
B96_ARC = 'c889108b36c612db714bd85c64a7279f8caa83548bef23d49126eb17ee92e9a7'
B96_SIZE = 882152
B94 = '522bb283be99b11271c32a25457657d002799f6634527ba4c6b6236402eafa98'
B94_ARC = '43f4d00651f9b3f7c11c7f9791276f3db9fbdca828fa11ba530e0dfb8e6dd3dd'
B71B = 'a41a63ba9fd4b0156d87fc5e72f9a45ae8a7f957d2028ebc81b6d9b174e67ff7'
B71B_ARC = '6f731c63dc251b004669b727abfd473878585f3373e260634fc31aaa0d1fb7de'


def require(condition, message):
    if not condition:
        raise ValueError(message)


def word(data, offset):
    return struct.unpack_from('<I', data, offset)[0]


def image(data, offset, end, machine):
    size, crc = struct.unpack_from('<II', data, offset + 60)
    require(HEADER <= size <= end - offset, f'Invalid bounds at {offset:#x}')
    part = data[offset:offset + size]
    require(struct.unpack_from('<4sHHI', part) == (b'BAPP', 2, HEADER, machine),
            f'Unexpected header at {offset:#x}')
    require(part[12:60] == data[12:60], f'Identity mismatch at {offset:#x}')
    require(zlib.crc32(part[:64] + bytes(4) + part[68:]) == crc,
            f'CRC mismatch at {offset:#x}')
    return part


def reader_size(arc):
    magic, version, length, size = struct.unpack_from('<4sIII', arc, len(arc) - 16)
    require((magic, version, size) == (b'PLRF', 1, 192) and size < length <= len(arc) - HEADER - 16,
            'Invalid PilotLog trailer')
    manifest = arc[-16-size:-16]
    require(struct.unpack_from('<4sIII', manifest) == (b'PLMF', 1, 4, 2),
            'Unexpected PilotLog reader version')
    parts = arc[-16-length:-16-size]
    for i, file_type in enumerate((0xfeb, 0xfeb, 0xff9, 0xff8)):
        index, kind, n, digest = struct.unpack_from('<III32s', manifest, 16 + i * 44)
        require((index, kind) == (i + 1, file_type) and 0 < n <= len(parts)
                and sha256(parts[:n]).digest() == digest, f'Invalid PilotLog component {i + 1}')
        parts = parts[n:]
    require(not parts, 'Trailing data in PilotLog bundle')
    return length + 16


def check_explorer(data, master, beeb, arc, build):
    require(data[12:60] == struct.pack('<24s24s', b'elite-agent', b'bbc-auto-20261215')
            and not any(data[68:4096]), 'Unexpected shared identity or padding')
    require(0x58000 - 4096 - len(master) < 4096 and ARC - 0x58000 - len(beeb) < 4096,
            'Unexpected BBC child extent')
    require(data[4096 + len(master):0x58000] == b'\xff' * (0x58000 - 4096 - len(master))
            and not any(data[0x58000 + len(beeb):ARC]), 'Invalid child padding')
    require(f'Classic {build}-log pursuit'.encode() in arc and b'Chart exploration' in arc
            and b'Systems visited' in arc and b'Elite achieved' not in arc,
            f'Missing {build} Explorer or unexpected stop on Elite')
    if build != 'B94':
        require(b'Chart retries' in arc and b'Chart target' in arc, 'Missing chart diagnostics')
    bundle = reader_size(arc)
    # Master takes only its measured footprint at the top of SRAM, rounded to 64 bytes.
    master_ram = 0x20080000 - ((word(master, 72) + word(master, 76) + 63) & ~63)
    splashes = []
    for part, offset, ram, limit in (
        (master, 4096, master_ram, 72 * 1024),
        (beeb, 0x58000, 0x11410000, 40 * 1024),
        (arc, ARC, 0x11740000, 256 * 1024),
    ):
        start = SLOT + offset
        load, size, bss, stack = struct.unpack_from('<IIII', part, 68)
        require(word(part, 148) == ram and bss + size <= limit
                and stack == (2048 if offset == ARC else 3072), f'Invalid RAM at {offset:#x}')
        require(start + HEADER <= load and load + size == start + len(part) - (bundle if offset == ARC else 0)
                and not any(part[84:128]), f'Invalid load address or embedded disc at {offset:#x}')
        for ptr in struct.unpack_from('<5I', part, 128):
            require(ptr & 1 and start + HEADER <= ptr < load, f'Invalid Thumb callback at {offset:#x}')
        hook = word(part, 128) - 1 - start
        require(hook % 4 == 0 and start + hook + 8 <= load and word(part, hook) == 0x47704800,
                f'Unexpected splash callback at {offset:#x}')
        splashes.append(word(part, hook + 4))
    descriptor = splashes[0] - SLOT
    require(len(set(splashes)) == 1 and ARC + HEADER <= descriptor <= len(data) - bundle - 8,
            'All three splash callbacks must reference the same A3000 descriptor')
    width, height, pixels = struct.unpack_from('<HHI', data, descriptor)
    require((width, height) == (480, 256) and SLOT + ARC + HEADER <= pixels <= word(arc, 68) - 61440,
            'Invalid splash dimensions or address')
    artwork = data[pixels-SLOT:pixels-SLOT+61440]
    require(data.count(artwork) == 1, 'Expected one shared splash')


def verify(data, source_rebuild=False, legacy_b71b=False, *, legacy_b94=False, legacy_b96=False):
    require(sum((legacy_b94, legacy_b71b, legacy_b96)) <= 1, 'Ambiguous archive selection')
    expected, expected_arc, total, beeb_at, arc_at = (
        (B71B, B71B_ARC, 867080, 421888, 0xb7000) if legacy_b71b else
        (B94, B94_ARC, 881260, 0x58000, ARC) if legacy_b94 else
        (B96, B96_ARC, B96_SIZE, 0x58000, ARC) if legacy_b96 else
        (B97, B97_ARC, B97_SIZE, 0x58000, ARC))
    require(len(data) == total, 'Unexpected package length')
    require(len(image(data, 0, total, 0x105)) == total, 'Incorrect container size')
    master = image(data, 4096, beeb_at, 3)
    beeb = image(data, beeb_at, arc_at, 1)
    arc = image(data, arc_at, total, 5)
    require(arc_at + len(arc) == total, 'Unexpected trailing bytes')
    if not legacy_b71b:
        check_explorer(data, master, beeb, arc, 'B94' if legacy_b94 else 'B96' if legacy_b96 else 'B97')
    require(sha256(arc).hexdigest() == expected_arc, 'Unexpected A3000 payload')
    digest = sha256(data).hexdigest()
    if not source_rebuild:
        require(digest == expected, 'Package differs from checkpoint')
    return digest


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('package', type=Path)
    parser.add_argument('--source-rebuild', action='store_true',
                        help='allow host-specific BBC build bytes, retaining the pinned A3000 digest')
    archive = parser.add_mutually_exclusive_group()
    archive.add_argument('--legacy-b96', action='store_true', help='verify the B96 Explorer release')
    archive.add_argument('--legacy-b94', action='store_true', help='verify the B94 Explorer release')
    archive.add_argument('--legacy-b71b', action='store_true', help='verify the B71b Guard release')
    args = parser.parse_args()
    try:
        digest = verify(args.package.read_bytes(), args.source_rebuild, args.legacy_b71b,
                        legacy_b94=args.legacy_b94, legacy_b96=args.legacy_b96)
    except (OSError, ValueError, struct.error) as exc:
        sys.exit(str(exc))
    print('Package SHA-256', digest)
    print('Verified Master, Model B and A3000 headers and CRCs')
    if not args.legacy_b71b:
        build, digest = ('B94', B94_ARC) if args.legacy_b94 else (
            ('B96', B96_ARC) if args.legacy_b96 else ('B97', B97_ARC))
        print(f'Verified shared splash, PilotLog reader and {build} A3000 SHA-256', digest)
