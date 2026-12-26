#!/usr/bin/env python3
"""Select two DDR3 ranks and the boot controller for KING6818 2 GiB."""
import argparse
from pathlib import Path
from hashlib import sha256
import struct

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('target', choices=('sd', 'emmc'))
parser.add_argument('output', type=Path)
args = parser.parse_args()
src = Path(__file__).resolve().parent / 'prebuilt/bl1-mmcboot.bin'
b = bytearray(src.read_bytes())
if sha256(b).hexdigest() != 'ef4d9521bbfb1eeba95962a7b62ed13bdefd3326d200fd1ade0f54089915f00e':
    raise ValueError('Unexpected BL1 revision')
# The helper at 0x1d24 samples GPIO E12. Keep the original pin setup
# and high branch. On KING6818 2G the low branch must also return 2.
for offset, word in [(0x1d48,0xe3130a01),(0x1d4c,0x0a000003),
                     (0x1d58,0xe3a00002),(0x1d60,0xe3a00001),
                     (0x1d64,0xe8bd8010),(0x1d68,0xc001e000),
                     (0x2c0c,0xebfffc44),(0x3198,0xffff5474)]:
    if struct.unpack_from('<I',b,offset)[0] != word:
        raise ValueError(hex(offset))
b[0x1d60] = 2
# NSIH NX_SDMMCBootInfo.PortNumber selects SDHC0 or SDHC2 user area.
if b[0x50] != 0:
    raise ValueError('Expected SDHC0 input')
if args.target == 'emmc':
    b[0x50] = 2
args.output.write_bytes(b)
