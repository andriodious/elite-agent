"""Bind each staged BBC boot callback to the A3000 splash descriptor."""
from pathlib import Path
import re
import subprocess
import sys


def bind(elf, source):
    symbols = subprocess.check_output(['arm-none-eabi-nm', '--defined-only', elf], text=True)
    match = re.search(r'^([0-9a-f]+) . elite_splash$', symbols, re.M)
    if not match or not 0x10ea8000 <= int(match[1], 16) < 0x10f00000:
        raise ValueError('Missing or invalid A3000 splash address')
    callback = ('static const struct machine_boot_image *elite_boot_image(void) '
                '{ return (const struct machine_boot_image *)0x' + match[1] + 'u; }')
    text = source.read_text()
    if 'MACHINE_MODEL_BBC_B,' in text and '.boot_image =' not in text:
        marker = 'APP_HEADER(.machine = MACHINE_MODEL_BBC_B,'
        if text.count(marker) != 1:
            raise ValueError('Expected one Model B header')
        text = text.replace(marker, callback + '\nAPP_HEADER(.boot_image = elite_boot_image, '
                            '.machine = MACHINE_MODEL_BBC_B,')
    else:
        text, count = re.subn(r'extern const struct machine_boot_image elite_splash;.*\n'
                              r'static const struct machine_boot_image .+?return &elite_splash; \}',
                              callback, text)
        if count != 1:
            raise ValueError('Expected one Master splash callback')
    source.write_text(text)


if __name__ == '__main__':
    bind(Path(sys.argv[1]), Path(sys.argv[2]))
