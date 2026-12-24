#!/usr/bin/env python3
"""MechCommander 1 (Gold) containers, read-only: FST archives, packet files
and the LZ they are packed with (planning/future-features/MC1-IMPORT.md).

MC1's data is copyrighted and never in this repository: these readers work
on a copy of the game the user supplies, and the tests build their own
archives.

An MC1 FST has no version word (MC2's has): a count, then one 262-byte
entry per file (offset, stored size, real size, 250 bytes of name), then
the files, each raw when its two sizes agree and LZ otherwise.

A packet file is MC2's (scripts/pakfile.py): 0xFEEDFACE or a checksum, the
offset of the first packet, a seek table of one int per packet with the
storage type in its top three bits. MC1 uses raw (0), LZ (2: the unpacked
size, then the data) and nul (7).

The LZ is mclib/lzdecomp.cpp's original codec: LZW, codes packed low bit
first, 9 bits after a CLEAR (256), a bit wider each time the next free code
reaches 512, 1024 and 2048, EOF (257), table codes from 258.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pakfile  # noqa: E402
from pakfile import NUL, PACKET_FILE_VERSION, RAW, TYPE_SHIFT  # noqa: E402

FST_ENTRY = struct.Struct('<iii250s')
LZ = 2      # a packet storage type MC2's own files no longer use
CLEAR, EOF, FIRST_FREE, MAX_CODES = 256, 257, 258, 1 << 12


class FormatError(ValueError):
    pass


def normalize_name(name):
    """A file's name as the archives are searched: lower case, backslashes."""
    return name.lower().replace('/', '\\')


def lz_decompress(src, expected=None):
    """The bytes an LZ stream unpacks to. Raises FormatError on a stream
    that ends before its EOF code, names a code not yet in the table, or
    unpacks past `expected` bytes."""
    out = bytearray()
    strings = {}
    pos = bits = nbits = 0
    width, limit, free = 9, 512, FIRST_FREE
    old = None
    while True:
        while nbits < width:
            if pos >= len(src):
                raise FormatError('LZ data ends before its EOF code')
            bits |= src[pos] << nbits
            pos += 1
            nbits += 8
        code = bits & ((1 << width) - 1)
        bits >>= width
        nbits -= width
        if code == EOF:
            break
        if code == CLEAR:
            strings = {}
            width, limit, free = 9, 512, FIRST_FREE
            old = None
            continue
        if old is None:
            if code > 255:
                raise FormatError('LZ data starts with a table code')
            old = bytes([code])
            out += old
            continue
        if code < 256:
            cur = bytes([code])
        elif code in strings:
            cur = strings[code]
        elif code == free:
            cur = old + old[:1]
        else:
            raise FormatError('LZ code %d is not in the table' % code)
        out += cur
        if expected is not None and len(out) > expected:
            raise FormatError('LZ data unpacks past its stated size')
        if free < MAX_CODES:
            strings[free] = old + cur[:1]
            free += 1
        if free >= limit and width < 12:
            width += 1
            limit <<= 1
        old = cur
    return bytes(out)


def lz_compress(data):
    """LZ for the tests' fixtures: correct, not tight (it never clears)."""
    out = bytearray()
    state = {'bits': 0, 'nbits': 0, 'width': 9, 'limit': 512, 'free': FIRST_FREE, 'sent': 0}

    def emit(code, data_code=True):
        state['bits'] |= code << state['nbits']
        state['nbits'] += state['width']
        while state['nbits'] >= 8:
            out.append(state['bits'] & 255)
            state['bits'] >>= 8
            state['nbits'] -= 8
        if not data_code:
            return
        state['sent'] += 1
        if state['sent'] == 1:
            return      # the reader makes no table entry after the first code
        if state['free'] < MAX_CODES:
            state['free'] += 1
        if state['free'] >= state['limit'] and state['width'] < 12:
            state['width'] += 1
            state['limit'] <<= 1

    emit(CLEAR, False)
    table = {}
    next_code = FIRST_FREE
    cur = b''
    for byte in data:
        nxt = cur + bytes([byte])
        if len(nxt) == 1 or nxt in table:
            cur = nxt
            continue
        emit(cur[0] if len(cur) == 1 else table[cur])
        if next_code < MAX_CODES:
            table[nxt] = next_code
            next_code += 1
        cur = bytes([byte])
    if cur:
        emit(cur[0] if len(cur) == 1 else table[cur])
    emit(EOF, False)
    if state['nbits']:
        out.append(state['bits'] & 255)
    return bytes(out)


class Fst:
    """An MC1 fast file. names() are lower case with backslashes."""

    def __init__(self, path):
        self.path = path
        with open(path, 'rb') as f:
            self.data = f.read()
        if len(self.data) < 4:
            raise FormatError('%s: too short for an FST' % path)
        count, = struct.unpack_from('<i', self.data, 0)
        if count < 0 or 4 + count * FST_ENTRY.size > len(self.data):
            raise FormatError('%s: not an MC1 FST (count %d)' % (path, count))
        self.entries = {}
        for i in range(count):
            off, size, real, name = FST_ENTRY.unpack_from(self.data, 4 + i * FST_ENTRY.size)
            name = normalize_name(name.split(b'\0', 1)[0].decode('latin-1'))
            if off < 0 or size < 0 or real < 0 or off + size > len(self.data):
                raise FormatError('%s: entry %s lies outside the file' % (path, name))
            self.entries[name] = (off, size, real)

    def names(self):
        return list(self.entries)

    def read(self, name):
        off, size, real = self.entries[normalize_name(name)]
        raw = self.data[off:off + size]
        if size == real:
            return raw
        out = lz_decompress(raw, real)
        if len(out) != real:
            raise FormatError('%s: %s unpacks to %d bytes, not %d' % (self.path, name, len(out), real))
        return out


def write_fst(path, files, pack=()):
    """An MC1 FST from {name: bytes}, for tests; names in `pack` are LZ."""
    body = bytearray()
    table = bytearray(struct.pack('<i', len(files)))
    base = 4 + len(files) * FST_ENTRY.size
    for name, data in files.items():
        stored = lz_compress(data) if name in pack else data
        table += FST_ENTRY.pack(base + len(body), len(stored), len(data), name.encode('latin-1'))
        body += stored
    with open(path, 'wb') as f:
        f.write(table + body)


def read_packets(data):
    """The packets of a packet file, unpacked; None for a nul packet."""
    try:
        spans = pakfile.packet_spans(data)
    except pakfile.PakError as e:       # a seek table that runs backwards or past the file
        raise FormatError(str(e)) from None
    out = []
    for kind, off, end in spans:
        if kind == NUL or end == off:
            out.append(None)
        elif kind == RAW:
            out.append(data[off:end])
        elif kind == LZ:
            if end - off < 4:
                raise FormatError('packet is too short for its size')
            size, = struct.unpack_from('<I', data, off)
            got = lz_decompress(data[off + 4:end], size)
            if len(got) != size:
                raise FormatError('packet unpacks to %d bytes, not %d' % (len(got), size))
            out.append(got)
        else:
            raise FormatError('packet storage type %d is not one MC1 uses' % kind)
    return out


def write_packets(packets, pack=False):
    """A packet file from a list of bytes (None: a nul packet), for tests."""
    first = 8 + 4 * len(packets)
    table, body = [], bytearray()
    for p in packets:
        off = first + len(body)
        if p is None:
            table.append((NUL << TYPE_SHIFT) | off)
        elif pack:
            table.append((LZ << TYPE_SHIFT) | off)
            body += struct.pack('<I', len(p)) + lz_compress(p)
        else:
            table.append((RAW << TYPE_SHIFT) | off)
            body += p
    return struct.pack('<II', PACKET_FILE_VERSION, first) + struct.pack('<%dI' % len(table), *table) + bytes(body)
