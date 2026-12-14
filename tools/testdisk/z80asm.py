# ---------------------------------------------------------------------------
#  M88-Custom - a small Z80 assembler for the test disk
#  Copyright (C) 2026
#  2-clause BSD license
# ---------------------------------------------------------------------------
#  Two passes, one source file, Zilog syntax. Covers the instructions the test disk uses (most of the
#  documented set without IX/IY); anything else is an error rather than a guess.
#
#  Source:  label:  op  operands   ; comment
#  Directives: ORG n, EQU (name EQU n), DB (numbers and "strings"), DW, DS n[,fill], include "file",
#              PHASE n ... DEPHASE (code stored here but assembled to run at n, once copied there)
#  Numbers: 12, 0x1F, 1Fh, $1F, 'c'; expressions with + - * / ( ) & | << >> and labels; $ = this address.

import os
import re
import sys

R8 = {'b': 0, 'c': 1, 'd': 2, 'e': 3, 'h': 4, 'l': 5, '(hl)': 6, 'a': 7}
R16 = {'bc': 0, 'de': 1, 'hl': 2, 'sp': 3}
R16AF = {'bc': 0, 'de': 1, 'hl': 2, 'af': 3}
CC = {'nz': 0, 'z': 1, 'nc': 2, 'c': 3, 'po': 4, 'pe': 5, 'p': 6, 'm': 7}
ALU = {'add': 0, 'adc': 1, 'sub': 2, 'sbc': 3, 'and': 4, 'xor': 5, 'or': 6, 'cp': 7}
ROT = {'rlc': 0, 'rrc': 1, 'rl': 2, 'rr': 3, 'sla': 4, 'sra': 5, 'sll': 6, 'srl': 7}
SIMPLE = {
    'nop': [0x00], 'halt': [0x76], 'di': [0xF3], 'ei': [0xFB], 'ret': [0xC9], 'exx': [0xD9],
    'rlca': [0x07], 'rrca': [0x0F], 'rla': [0x17], 'rra': [0x1F], 'cpl': [0x2F], 'scf': [0x37], 'ccf': [0x3F],
    'daa': [0x27], 'neg': [0xED, 0x44], 'ldir': [0xED, 0xB0], 'lddr': [0xED, 0xB8], 'ldi': [0xED, 0xA0],
    'cpir': [0xED, 0xB1], 'reti': [0xED, 0x4D], 'retn': [0xED, 0x45],
}


class AsmError(Exception):
    pass


class Assembler:
    def __init__(self):
        self.symbols = {}
        self.final = False

    # --- expressions
    def value(self, text):
        t = text.strip()
        def num(m):
            s = m.group(0)
            if s.lower().startswith('0x'):
                return str(int(s, 16))
            if s.startswith('$') and len(s) > 1:
                return str(int(s[1:], 16))
            if s[-1] in 'hH' and re.fullmatch(r'[0-9][0-9A-Fa-f]*[hH]', s):
                return str(int(s[:-1], 16))
            return s
        t = re.sub(r"'(.)'", lambda m: str(ord(m.group(1))), t)
        t = re.sub(r'\$[0-9A-Fa-f]+|0[xX][0-9A-Fa-f]+|\b[0-9][0-9A-Fa-f]*[hH]\b', num, t)
        t = re.sub(r'(?<![\w$])\$(?![\w$])', str(self.pc), t)
        def sym(m):
            name = m.group(0)
            key = name.lower()
            if key in self.symbols:
                return str(self.symbols[key])
            if self.final:
                raise AsmError('unknown label ' + name)
            return '0'
        t = re.sub(r'\b[A-Za-z_.][\w.]*\b', sym, t)
        if not re.fullmatch(r'[0-9+\-*/()&|<> ]*', t):
            raise AsmError('bad expression ' + text)
        return int(eval(t.replace('/', '//'))) if t.strip() else 0

    def byte(self, text):
        v = self.value(text)
        if self.final and not -128 <= v <= 255:
            raise AsmError('byte out of range: ' + text)
        return v & 0xFF

    def word(self, text):
        v = self.value(text)
        return [v & 0xFF, (v >> 8) & 0xFF]

    def rel(self, text, size):
        d = self.value(text) - (self.pc + size)
        if self.final and not -128 <= d <= 127:
            raise AsmError('relative jump out of range: ' + text)
        return d & 0xFF

    # --- operands
    @staticmethod
    def split(ops):
        out, depth, cur, quote = [], 0, '', False
        for ch in ops:
            if ch == '"':
                quote = not quote
            if ch == '(' and not quote:
                depth += 1
            if ch == ')' and not quote:
                depth -= 1
            if ch == ',' and depth == 0 and not quote:
                out.append(cur.strip())
                cur = ''
            else:
                cur += ch
        if cur.strip():
            out.append(cur.strip())
        return out

    @staticmethod
    def mem(op):            # "(expr)" -> "expr", else None
        if op.startswith('(') and op.endswith(')'):
            inner = op[1:-1].strip()
            depth = 0
            for i, ch in enumerate(op):
                depth += ch == '('
                depth -= ch == ')'
                if depth == 0 and i < len(op) - 1:
                    return None
            return inner
        return None

    def encode(self, op, args):
        a = [x.lower() for x in args]
        n = len(args)
        if op in SIMPLE and n == 0:
            return SIMPLE[op]
        if op == 'ld' and n == 2:
            d, s = a
            if d in R8 and s in R8 and not (d == s == '(hl)'):
                return [0x40 | R8[d] << 3 | R8[s]]
            if d in R8 and self.mem(s) is None and s not in R16:
                return [0x06 | R8[d] << 3, self.byte(args[1])]
            if d == 'a' and s in ('(bc)', '(de)'):
                return [0x0A if s == '(bc)' else 0x1A]
            if s == 'a' and d in ('(bc)', '(de)'):
                return [0x02 if d == '(bc)' else 0x12]
            if d == 'a' and self.mem(s) is not None:
                return [0x3A] + self.word(self.mem(args[1]))
            if s == 'a' and self.mem(d) is not None:
                return [0x32] + self.word(self.mem(args[0]))
            if d in R16 and self.mem(s) is None:
                return [0x01 | R16[d] << 4] + self.word(args[1])
            if d == 'hl' and self.mem(s) is not None:
                return [0x2A] + self.word(self.mem(args[1]))
            if s == 'hl' and self.mem(d) is not None:
                return [0x22] + self.word(self.mem(args[0]))
            if d in R16 and self.mem(s) is not None:
                return [0xED, 0x4B | R16[d] << 4] + self.word(self.mem(args[1]))
            if s in R16 and self.mem(d) is not None:
                return [0xED, 0x43 | R16[s] << 4] + self.word(self.mem(args[0]))
            if d == 'sp' and s == 'hl':
                return [0xF9]
            if d == 'i' and s == 'a':
                return [0xED, 0x47]
            if d == 'a' and s == 'i':
                return [0xED, 0x57]
        if op in ('inc', 'dec') and n == 1:
            r = a[0]
            if r in R8:
                return [(0x04 if op == 'inc' else 0x05) | R8[r] << 3]
            if r in R16:
                return [(0x03 if op == 'inc' else 0x0B) | R16[r] << 4]
        if op in ALU:
            if n == 2 and a[0] == 'a':
                a, args, n = a[1:], args[1:], 1
            if n == 2 and op in ('add', 'adc', 'sbc') and a[0] == 'hl' and a[1] in R16:
                if op == 'add':
                    return [0x09 | R16[a[1]] << 4]
                return [0xED, (0x4A if op == 'adc' else 0x42) | R16[a[1]] << 4]
            if n == 1:
                if a[0] in R8:
                    return [0x80 | ALU[op] << 3 | R8[a[0]]]
                return [0xC6 | ALU[op] << 3, self.byte(args[0])]
        if op in ROT and n == 1 and a[0] in R8:
            return [0xCB, ROT[op] << 3 | R8[a[0]]]
        if op in ('bit', 'set', 'res') and n == 2 and a[1] in R8:
            base = {'bit': 0x40, 'res': 0x80, 'set': 0xC0}[op]
            return [0xCB, base | (self.value(args[0]) & 7) << 3 | R8[a[1]]]
        if op == 'jp':
            if n == 1 and a[0] == '(hl)':
                return [0xE9]
            if n == 1:
                return [0xC3] + self.word(args[0])
            if n == 2 and a[0] in CC:
                return [0xC2 | CC[a[0]] << 3] + self.word(args[1])
        if op == 'jr':
            if n == 1:
                return [0x18, self.rel(args[0], 2)]
            if n == 2 and a[0] in ('nz', 'z', 'nc', 'c'):
                return [0x20 | CC[a[0]] << 3, self.rel(args[1], 2)]
        if op == 'djnz' and n == 1:
            return [0x10, self.rel(args[0], 2)]
        if op == 'call':
            if n == 1:
                return [0xCD] + self.word(args[0])
            if n == 2 and a[0] in CC:
                return [0xC4 | CC[a[0]] << 3] + self.word(args[1])
        if op == 'ret' and n == 1 and a[0] in CC:
            return [0xC0 | CC[a[0]] << 3]
        if op == 'rst' and n == 1:
            return [0xC7 | (self.value(args[0]) & 0x38)]
        if op in ('push', 'pop') and n == 1 and a[0] in R16AF:
            return [(0xC5 if op == 'push' else 0xC1) | R16AF[a[0]] << 4]
        if op == 'ex' and n == 2:
            if a == ['de', 'hl']:
                return [0xEB]
            if a == ['af', "af'"]:
                return [0x08]
            if a == ['(sp)', 'hl']:
                return [0xE3]
        if op == 'out' and n == 2 and a[1] == 'a' and self.mem(a[0]) not in (None, 'c'):
            return [0xD3, self.byte(self.mem(args[0]))]
        if op == 'in' and n == 2 and a[0] == 'a' and self.mem(a[1]) not in (None, 'c'):
            return [0xDB, self.byte(self.mem(args[1]))]
        if op == 'out' and n == 2 and a[0] == '(c)' and a[1] in R8 and a[1] != '(hl)':
            return [0xED, 0x41 | R8[a[1]] << 3]
        if op == 'in' and n == 2 and a[1] == '(c)' and a[0] in R8 and a[0] != '(hl)':
            return [0xED, 0x40 | R8[a[0]] << 3]
        if op == 'im' and n == 1:
            return [0xED, {0: 0x46, 1: 0x56, 2: 0x5E}[self.value(args[0])]]
        raise AsmError('unknown instruction: %s %s' % (op, ', '.join(args)))

    def data(self, op, args):
        out = []
        if op == 'db':
            for x in args:
                if x.startswith('"') and x.endswith('"'):
                    out += list(x[1:-1].encode('ascii'))
                else:
                    out.append(self.byte(x))
        elif op == 'dw':
            for x in args:
                out += self.word(x)
        elif op == 'ds':
            fill = self.byte(args[1]) if len(args) > 1 else 0
            out = [fill] * self.value(args[0])
        return out

    def run(self, lines):
        for final in (False, True):
            self.final = final
            self.pc = 0
            self.phase = 0              # where the bytes are stored, less where the code will run
            defined = set()
            out = {}
            for no, raw in enumerate(lines, 1):
                line = uncomment(raw).rstrip()
                if not line.strip():
                    continue
                try:
                    m = re.match(r'^([A-Za-z_.][\w.]*):?\s+equ\s+(.*)$', line.strip(), re.I)
                    if m:
                        name = m.group(1).lower()
                        if name in defined:
                            raise AsmError('name defined twice: ' + m.group(1))
                        defined.add(name)
                        self.symbols[name] = self.value(m.group(2))
                        continue
                    m = re.match(r'^([A-Za-z_.][\w.]*):(.*)$', line.strip())
                    if m:
                        name = m.group(1).lower()
                        if name in defined:
                            raise AsmError('name defined twice: ' + m.group(1))
                        defined.add(name)
                        self.symbols[name] = self.pc
                        line = m.group(2)
                    if not line.strip():
                        continue
                    parts = line.strip().split(None, 1)
                    op = parts[0].lower()
                    args = self.split(parts[1]) if len(parts) > 1 else []
                    if op == 'org':
                        self.pc = self.value(args[0])
                        self.phase = 0
                        continue
                    if op == 'phase':           # code that is copied to another address to run there
                        self.phase += self.pc
                        self.pc = self.value(args[0])
                        self.phase -= self.pc
                        continue
                    if op == 'dephase':
                        self.pc += self.phase
                        self.phase = 0
                        continue
                    code = self.data(op, args) if op in ('db', 'dw', 'ds') else self.encode(op, args)
                    for b in code:
                        if self.pc + self.phase in out:     # two parts placed on the same address
                            raise AsmError('%04X is written twice' % (self.pc + self.phase))
                        out[self.pc + self.phase] = b
                        self.pc += 1
                except AsmError as e:
                    raise AsmError('line %d: %s\n  %s' % (no, e, raw.rstrip()))
        return out


def uncomment(raw):
    """The line up to its comment: the first ; outside a "string" or a 'c' character (a quote in a comment is fine)."""
    q = None
    for i, c in enumerate(raw):
        if q:
            if c == q:
                q = None
        elif c == '"' or (c == "'" and raw[i + 2:i + 3] == "'"):
            q = c
        elif c == ';':
            return raw[:i]
    return raw


def read_source(path, depth=0):
    """The lines of a source file, with each  include "file"  replaced by that file's lines (relative to it)."""
    if depth > 8:
        raise AsmError('includes nested too deep: ' + path)
    out = []
    with open(path, encoding='utf-8') as f:
        for raw in f.read().splitlines():
            m = re.match(r'^\s*include\s+"([^"]+)"\s*(;.*)?$', raw, re.I)
            if m:
                out += read_source(os.path.join(os.path.dirname(path), m.group(1)), depth + 1)
            else:
                out.append(raw)
    return out


def assemble(path):
    lines = read_source(path)
    asm = Assembler()
    return asm.run(lines), asm.symbols


if __name__ == '__main__':
    mem, syms = assemble(sys.argv[1])
    lo, hi = min(mem), max(mem)
    print('%04X-%04X, %d bytes' % (lo, hi, len(mem)))
