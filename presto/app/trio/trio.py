"""Join the relocated BBC prefix and A3000 child and verify before publishing."""
from argparse import ArgumentParser
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

parser = ArgumentParser(description=__doc__)
parser.add_argument('prefix', type=Path)
parser.add_argument('arc', type=Path)
parser.add_argument('output', type=Path)
parser.add_argument('--source-rebuild', action='store_true')
args = parser.parse_args()
bbc = args.prefix.read_bytes()
arc = args.arc.read_bytes()
offset = (len(bbc) + 4095) & ~4095
if offset != 0xa8000 or offset + len(arc) > 0x100000:
    sys.exit('Unexpected plugin slot layout')
if (struct.unpack_from('<4sHHI', bbc) != (b'BAPP', 2, 152, 0x103)
        or struct.unpack_from('<II', bbc, 60) !=
        (len(bbc), zlib.crc32(bbc[:64] + bytes(4) + bbc[68:]))):
    sys.exit('Invalid BBC prefix')
data = bytearray(bbc + bytes(offset - len(bbc)) + arc)
struct.pack_into('<I', data, 8, 0x105)
struct.pack_into('<II', data, 60, len(data), 0)
struct.pack_into('<I', data, 64, zlib.crc32(data))
with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
    image = Path(tmp) / 'elite-agent.bin'
    image.write_bytes(data)
    command = [sys.executable, Path(__file__).with_name('verify.py')]
    if args.source_rebuild:
        command.append('--source-rebuild')
    subprocess.run(command + [image], check=True)
    image.replace(args.output)
