"""Verify the checkpoint container and each machine header."""
import hashlib
from pathlib import Path
import struct
import sys
import zlib

from argparse import ArgumentParser

parser = ArgumentParser(description=__doc__)
parser.add_argument("package", type=Path)
parser.add_argument("--source-rebuild", action="store_true")
args = parser.parse_args()
data = args.package.read_bytes()
expected = 'a41a63ba9fd4b0156d87fc5e72f9a45ae8a7f957d2028ebc81b6d9b174e67ff7'
for offset, machine, end in ((0, 0x105, len(data)), (4096, 3, 421888),
                             (421888, 1, 0xb7000), (0xb7000, 5, len(data))):
    size, crc = struct.unpack_from('<II', data, offset + 60)
    child = data[offset:offset + size]
    if size < 152 or offset + size > end or child[12:60] != data[12:60]:
        sys.exit(f'Invalid bounds or identity at {offset:#x}')
    if struct.unpack_from('<4sHHI', child) != (b'BAPP', 2, 152, machine):
        sys.exit(f'Unexpected header at {offset:#x}')
    if zlib.crc32(child[:64] + bytes(4) + child[68:]) != crc:
        sys.exit(f'CRC mismatch at {offset:#x}')
if len(data) != 867080 or hashlib.sha256(data[0xb7000:]).hexdigest() != '6f731c63dc251b004669b727abfd473878585f3373e260634fc31aaa0d1fb7de':
    sys.exit('Unexpected length or A3000 payload')
print('Package SHA-256', hashlib.sha256(data).hexdigest())
if not args.source_rebuild and hashlib.sha256(data).hexdigest() != expected:
    sys.exit('Package differs from checkpoint')
print('Verified Master, Model B and A3000 headers and CRCs')
