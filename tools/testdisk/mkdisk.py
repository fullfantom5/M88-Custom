# ---------------------------------------------------------------------------
#  M88-Custom - build the test disk
#  2-clause BSD license
# ---------------------------------------------------------------------------
#  py -3 mkdisk.py <out-dir> [--wp]
#    testdisk.d88  the program on tracks 0-7 (boots in N88-BASIC V2), N88 directory and FAT like M88's format
#    blank.d88     an N88-formatted 2D disk for drive 2 (the write tests use track 70)
#    testtape.cmt  page 2G's tape: A5h, then 01h-FFh three times
#    blank.t88     page 2H's blank tape, to record on
#  --wp sets the write-protect flag on testdisk.d88.

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from z80asm import assemble


def n88_image():
    buf = bytearray(b'\xff' * (80 * 16 * 256))
    buf[0] = 0xc9                                       # IPL: RET
    buf[0x25c00:0x25d00] = bytes(256)                   # ID sector
    buf[0x25c01] = 0xff
    for base in (0x25d00, 0x25e00, 0x25f00):            # FAT x3: the directory track's clusters reserved
        buf[base + 0x4a] = 0xfe
        buf[base + 0x4b] = 0xfe
    return buf


def d88(buf, name, protect):
    hdr = bytearray(0x2b0)
    hdr[0:len(name)] = name.encode('ascii')
    hdr[0x1a] = 0x10 if protect else 0
    tracks = bytearray()
    for t in range(80):
        struct.pack_into('<I', hdr, 0x20 + t * 4, 0x2b0 + len(tracks))
        for r in range(1, 17):
            tracks += struct.pack('<BBBBHBBB5xH', t // 2, t & 1, r, 1, 16, 0, 0, 0, 256)
            off = (t * 16 + r - 1) * 256
            tracks += buf[off:off + 256]
    struct.pack_into('<I', hdr, 0x1c, 0x2b0 + len(tracks))
    return bytes(hdr + tracks)


def main():
    out = sys.argv[1]
    protect = '--wp' in sys.argv[2:]
    here = os.path.dirname(os.path.abspath(__file__))
    mem, syms = assemble(os.path.join(here, 'testdisk.asm'))
    # tracks 0-1: C000h-DEFFh (below the timing page's interrupt table at DF00h); track 2: A000h-AFFFh and
    # track 3: 9000h-9FFFh, track 4: 8400h-8FFFh (sectors 1-12), track 5: 6000h-6FFFh, track 6: 5000h-5FFFh and
    # track 7: 4000h-4FFFh, track 8: 2000h-2FFFh and track 9: 3000h-3FFFh (loaded for pages R-U), tracks 10, 11 and 12:
    # 1000h-1FFFh, 0100h-0FFFh and 7000h-7FFFh (loaded for menu page 2),
    # which the program loads itself
    main_part = [a for a in mem if a >= 0xc000]
    extra = [a for a in mem if 0xa000 <= a < 0xc000]
    extra3 = [a for a in mem if 0x9000 <= a < 0xa000]
    extra4 = [a for a in mem if 0x8000 <= a < 0x9000]
    extra12 = [a for a in mem if 0x7000 <= a < 0x8000]
    extra5 = [a for a in mem if 0x6000 <= a < 0x7000]
    extra6 = [a for a in mem if 0x5000 <= a < 0x6000]
    extra7 = [a for a in mem if 0x4000 <= a < 0x5000]
    extra8 = [a for a in mem if 0x2000 <= a < 0x3000]
    extra10 = [a for a in mem if 0x1000 <= a < 0x2000]
    extra11 = [a for a in mem if a < 0x1000]
    extra9 = [a for a in mem if 0x3000 <= a < 0x4000]
    lo, hi = min(main_part), max(main_part)
    if lo != 0xc000 or hi >= 0xdf00:
        sys.exit('the program must fit C000-DEFF (tracks 0-1, below the timing page\'s interrupt table at DF00h), '
                 'it is %04X-%04X' % (lo, hi))
    if extra and (min(extra) < 0xa000 or max(extra) > 0xafff):
        sys.exit('the part on track 2 must fit A000-AFFF, it is %04X-%04X' % (min(extra), max(extra)))
    if extra4 and min(extra4) < 0x8400:
        sys.exit('the part on track 4 must fit 8400-8FFF, it is %04X-%04X' % (min(extra4), max(extra4)))
    if extra5 and min(extra5) < 0x6000:
        sys.exit('the part on track 5 must fit 6000-6FFF, it is %04X-%04X' % (min(extra5), max(extra5)))
    if extra6 and min(extra6) < 0x5000:
        sys.exit('the part on track 6 must fit 5000-5FFF, it is %04X-%04X' % (min(extra6), max(extra6)))
    if extra7 and min(extra7) < 0x4000:
        sys.exit('the part on track 7 must fit 4000-4FFF, it is %04X-%04X' % (min(extra7), max(extra7)))
    if extra8 and (min(extra8) < 0x2000 or max(extra8) > 0x2fff):
        sys.exit('the part on track 8 must fit 2000-2FFF, it is %04X-%04X' % (min(extra8), max(extra8)))
    if extra9 and max(extra9) > 0x3fff:
        sys.exit('the part on track 9 must fit 3000-3FFF')
    if extra11 and min(extra11) < 0x0100:
        sys.exit('the part on track 11 must fit 0100-0FFF')
    if syms['main'] != 0xc100:
        sys.exit('the IPL is over 256 bytes')
    buf = n88_image()
    for a, b in mem.items():
        buf[a - 0xc000 if a >= 0xc000 else 0x2000 + a - 0xa000 if a >= 0xa000 else 0x3000 + a - 0x9000 if a >= 0x9000
            else 0x4000 + a - 0x8400 if a >= 0x8000 else 0xc000 + a - 0x7000 if a >= 0x7000 else 0x5000 + a - 0x6000 if a >= 0x6000 else 0x6000 + a - 0x5000 if a >= 0x5000
            else 0x7000 + a - 0x4000 if a >= 0x4000 else 0x9000 + a - 0x3000 if a >= 0x3000 else 0x8000 + a - 0x2000 if a >= 0x2000 else 0xa000 + a - 0x1000 if a >= 0x1000 else 0xb000 + a] = b
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, 'testdisk.d88'), 'wb') as f:
        f.write(d88(buf, 'M88 TEST DISK', protect))
    with open(os.path.join(out, 'blank.d88'), 'wb') as f:
        f.write(d88(n88_image(), 'BLANK', False))
    # page 2G's tape: an A5h marker, then 01h-FFh three times (no 3Ah block or D3h header for M88's .cmt parser)
    with open(os.path.join(out, 'testtape.cmt'), 'wb') as f:
        f.write(bytes([0xA5]) + bytes(range(1, 256)) * 3)
    # page 2H's blank tape: the T88 header, a version tag (1.00) and END
    with open(os.path.join(out, 'blank.t88'), 'wb') as f:
        f.write(b'PC-8801 Tape Image(T88)\x00' + bytes([1, 0, 2, 0, 0, 1]) + bytes(4))
    print('program C000-%04X (%d bytes)%s%s, IPL %d bytes, write-protect %s'
          % (hi, hi - lo + 1, ', track 2 A000-%04X' % max(extra) if extra else '',
             (', track 3 9000-%04X' % max(extra3) if extra3 else '') +
             (', track 4 8400-%04X' % max(extra4) if extra4 else '') +
             (', track 5 6000-%04X' % max(extra5) if extra5 else '') +
             (', track 6 5000-%04X' % max(extra6) if extra6 else '') +
             (', track 7 4000-%04X' % max(extra7) if extra7 else '') +
             (', track 8 2000-%04X' % max(extra8) if extra8 else '') +
             (', track 9 3000-%04X' % max(extra9) if extra9 else '') +
             (', track 10 1000-%04X' % max(extra10) if extra10 else '') +
             (', track 11 0100-%04X' % max(extra11) if extra11 else '') +
             (', track 12 7000-%04X' % max(extra12) if extra12 else ''),
             syms['m_iplerr'] + 51 - 0xc000, 'on' if protect else 'off'))


if __name__ == '__main__':
    main()
