#!/usr/bin/env python3
"""Packet files (.pak), as mclib/packet.cpp reads them, and the two packets
the mission tools touch: a map's object list and object2.pak's types.

A packet file is a header (PACKET_FILE_VERSION, or a checksum, then the
offset of the first packet), a seek table of one int per packet (the
offset, with the storage type in its top three bits), then the packets.
A zlib packet (type 4) starts with its unpacked size. A packet's size is
the distance to the next offset.

A mission's .pak holds the map; packet 1 is its object list
(GameObjectManager::countTerrainObjects): a count, then 40 bytes per
object: type number, x, y, z, rotation (degrees), damage, team, parent id,
two ints of padding. Loading puts the object on the terrain (z is not
read) and gives it the cell's footprint; whether units can walk there is
the map's move data, made by the editor, which a new object does not
change.
"""

import struct
import zlib

PACKET_FILE_VERSION = 0xFEEDFACE
TYPE_SHIFT = 29
OFFSET_MASK = (1 << TYPE_SHIFT) - 1
RAW, ZLIB, NUL = 0, 4, 7
OBJECTS_PACKET = 1
OBJECT = struct.Struct('<iffffiiiii')
NO_PARENT = -1


class PakError(ValueError):
    pass


def _table(data):
    if len(data) < 8:
        raise PakError('too short for a packet file')
    first = struct.unpack_from('<I', data, 4)[0]
    count = first // 4 - 2
    if first < 8 or first % 4 or count < 0 or first > len(data):
        raise PakError('bad seek table')
    return list(struct.unpack_from('<%dI' % count, data, 8))


def _in_order(table):
    offs = [t & OFFSET_MASK for t in table]
    return all(b >= a for a, b in zip(offs, offs[1:]))


def _span(data, table, i):
    """(storage type, start, end) of packet i, as PacketFile::seekPacket
    sizes it: in an in-order table it ends at the next entry's offset (or
    the end of the file); out of order, at the nearest start of a packet
    with data after it."""
    if not 0 <= i < len(table):
        raise PakError('no packet %d (the file has %d)' % (i, len(table)))
    start = table[i] & OFFSET_MASK
    if _in_order(table):
        end = (table[i + 1] & OFFSET_MASK) if i + 1 < len(table) else len(data)
    else:
        end = min([t & OFFSET_MASK for t in table
                   if (t >> TYPE_SHIFT) != NUL and (t & OFFSET_MASK) > start] + [len(data)])
    if end > len(data) or end < start:
        raise PakError('packet %d runs past the file' % i)
    return table[i] >> TYPE_SHIFT, start, end


def packet_spans(data):
    """(storage type, start, end) of every packet, checked against the file."""
    table = _table(data)
    return [_span(data, table, i) for i in range(len(table))]


def packet_count(data):
    return len(_table(data))


def read_packet(data, i):
    """The unpacked bytes of packet i (raw, zlib or null)."""
    kind, start, end = _span(data, _table(data), i)
    if kind == RAW:
        return data[start:end]
    if kind == NUL:
        return b''
    if kind == ZLIB:
        if end - start < 4:
            raise PakError('packet %d is too short for its size' % i)
        size = struct.unpack_from('<I', data, start)[0]
        out = zlib.decompress(data[start + 4:end])
        if len(out) != size:
            raise PakError('packet %d unpacks to %d bytes, not %d' % (i, len(out), size))
        return out
    raise PakError('packet %d has storage type %d, which this tool cannot read' % (i, kind))


def packet_sizes(data):
    """Every packet's unpacked size, read from the table alone (a save has
    20000 slots, so a loop over read_packet takes a minute)."""
    table = _table(data)
    if not _in_order(table):
        return [len(read_packet(data, i)) for i in range(len(table))]
    ends = [t & OFFSET_MASK for t in table[1:]] + [len(data)]
    sizes = []
    for t, end in zip(table, ends):
        kind, start = t >> TYPE_SHIFT, t & OFFSET_MASK
        if kind == NUL:
            sizes.append(0)
        else:
            sizes.append(struct.unpack_from('<I', data, start)[0] if kind == ZLIB else end - start)
    return sizes


def replace_packet(data, i, payload):
    """The file with packet i replaced by payload, stored with zlib; the
    packets after it move, the others keep their bytes. The header is
    written as PACKET_FILE_VERSION, which the engine takes instead of a
    checksum."""
    table = _table(data)
    _kind, start, end = _span(data, table, i)
    body = struct.pack('<I', len(payload)) + zlib.compress(payload, 9)
    delta = len(body) - (end - start)
    out = []
    for k, t in enumerate(table):
        off = t & OFFSET_MASK
        if k == i:
            t = (ZLIB << TYPE_SHIFT) | off
        elif off > start or (off == start and k > i):     # an empty packet before it shares its start
            t = (t & ~OFFSET_MASK & 0xFFFFFFFF) | (off + delta)
        out.append(t)
    head = struct.pack('<II', PACKET_FILE_VERSION, struct.unpack_from('<I', data, 4)[0])
    return head + struct.pack('<%dI' % len(out), *out) + data[8 + 4 * len(table):start] + body + data[end:]


def remove_packet(data, i):
    """The file without packet i: the packets after it each move down one
    slot, and an empty slot is added at the end, so the table keeps its size."""
    table = _table(data)
    _kind, start, end = _span(data, table, i)
    if not _in_order(table):
        raise PakError('the packets are out of order')
    size = end - start
    out = table[:i] + [(t & ~OFFSET_MASK & 0xFFFFFFFF) | ((t & OFFSET_MASK) - size) for t in table[i + 1:]]
    out.append((NUL << TYPE_SHIFT) | (len(data) - size))
    head = struct.pack('<II', PACKET_FILE_VERSION, struct.unpack_from('<I', data, 4)[0])
    return head + struct.pack('<%dI' % len(out), *out) + data[8 + 4 * len(table):start] + data[end:]


def objects(data):
    """The map's objects: (type, x, y, z, rotation, damage, team, parent, pad, pad) each."""
    p = read_packet(data, OBJECTS_PACKET)
    if len(p) < 4:
        raise PakError('no object list in packet %d' % OBJECTS_PACKET)
    count = struct.unpack_from('<i', p, 0)[0]
    if count < 0 or len(p) < 4 + OBJECT.size * count:
        raise PakError('object list says %d objects in %d bytes' % (count, len(p)))
    return [OBJECT.unpack_from(p, 4 + OBJECT.size * k) for k in range(count)]


def add_objects(data, placed):
    """The mission file with placed objects, each a dict with type, x, y,
    rotation and team, added to the end of its object list."""
    mine = objects(data)
    new = b''.join(OBJECT.pack(o['type'], o['x'], o['y'], 0.0, o['rotation'], 0, o['team'], NO_PARENT, 0, 0)
                   for o in placed)
    body = struct.pack('<i', len(mine) + len(placed)) + b''.join(OBJECT.pack(*o) for o in mine) + new
    return replace_packet(data, OBJECTS_PACKET, body)


def _fit_value(text, key):
    for line in text.replace('\r', '').split('\n'):
        words = line.split('=', 1)
        if len(words) == 2 and words[0].split()[-1:] == [key]:
            return words[1].strip().strip('"')
    return None


def building_types(data):
    """{type number: name} of the building types (object class 1) in an
    object2.pak."""
    out = {}
    for i in range(packet_count(data)):
        try:
            text = read_packet(data, i).decode('latin-1')
        except (PakError, zlib.error):
            continue
        if _fit_value(text, 'ObjectTypeNum') == '1':
            name = _fit_value(text, 'Name')
            if name:
                out[i] = name
    return out
