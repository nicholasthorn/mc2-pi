#!/usr/bin/env python3
"""Tests for scripts/pakfile.py on packet files made here.

Run: python3 -m unittest discover -s scripts/tests
"""

import os
import struct
import sys
import unittest
import zlib

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import pakfile  # noqa: E402


def make_pak(packets, header=pakfile.PACKET_FILE_VERSION):
    """A packet file of (storage type, bytes) packets, as the data tools write one."""
    first = 8 + 4 * len(packets)
    table, body = [], b''
    for kind, data in packets:
        table.append((kind << pakfile.TYPE_SHIFT) | (first + len(body)))
        if kind == pakfile.ZLIB:
            data = struct.pack('<I', len(data)) + zlib.compress(data)
        body += data
    return struct.pack('<II', header, first) + struct.pack('<%dI' % len(table), *table) + body


def object_list(*records):
    return struct.pack('<i', len(records)) + b''.join(pakfile.OBJECT.pack(*r) for r in records)


TREE = (352, 10.0, 20.0, 300.0, 0.0, 0, -1, -1, 0, 0)
ROCK = (210, -30.0, 40.0, 310.0, 90.0, 0, -1, -1, 12, 1)
SHIP = {'type': 627, 'x': -1024.0, 'y': -9800.0, 'rotation': 180.0, 'team': -1}


class Packets(unittest.TestCase):
    def test_raw_zlib_and_null_packets_read_back(self):
        pak = make_pak([(pakfile.RAW, b'terrain'), (pakfile.ZLIB, b'objects' * 50), (pakfile.NUL, b''),
                        (pakfile.RAW, b'tail')])
        self.assertEqual(pakfile.packet_count(pak), 4)
        self.assertEqual(pakfile.read_packet(pak, 0), b'terrain')
        self.assertEqual(pakfile.read_packet(pak, 1), b'objects' * 50)
        self.assertEqual(pakfile.read_packet(pak, 2), b'')
        self.assertEqual(pakfile.read_packet(pak, 3), b'tail')

    def test_replacing_a_packet_moves_the_later_ones_and_keeps_the_rest(self):
        pak = make_pak([(pakfile.RAW, b'terrain'), (pakfile.ZLIB, b'old'), (pakfile.ZLIB, b'move data' * 9),
                        (pakfile.RAW, b'tail')])
        out = pakfile.replace_packet(pak, 1, b'a much longer packet than before' * 20)
        self.assertEqual(pakfile.read_packet(out, 1), b'a much longer packet than before' * 20)
        for i, data in ((0, b'terrain'), (2, b'move data' * 9), (3, b'tail')):
            self.assertEqual(pakfile.read_packet(out, i), data)
        # the later packets keep their storage type
        table = struct.unpack_from('<4I', out, 8)
        self.assertEqual([t >> pakfile.TYPE_SHIFT for t in table], [0, 4, 4, 0])

    def test_removing_a_packet_moves_the_later_ones_down_a_slot(self):
        pak = make_pak([(pakfile.RAW, b'terrain'), (pakfile.ZLIB, b'old' * 9), (pakfile.ZLIB, b'move data' * 9),
                        (pakfile.RAW, b'tail'), (pakfile.NUL, b'')])
        out = pakfile.remove_packet(pak, 1)
        self.assertEqual([pakfile.read_packet(out, i) for i in range(pakfile.packet_count(out))],
                         [b'terrain', b'move data' * 9, b'tail', b'', b''])
        self.assertEqual(pakfile.packet_sizes(out), [7, 81, 4, 0, 0])

    def test_a_checksum_header_becomes_the_version_the_engine_takes_instead(self):
        pak = make_pak([(pakfile.RAW, b'x'), (pakfile.RAW, object_list(TREE))], header=0x12345678)
        out = pakfile.replace_packet(pak, 1, object_list(TREE, ROCK))
        self.assertEqual(struct.unpack_from('<I', out, 0)[0], pakfile.PACKET_FILE_VERSION)

    def test_an_empty_packet_ends_at_the_next_entry_as_the_engine_reads_it(self):
        pak = make_pak([(pakfile.RAW, b'x'), (pakfile.RAW, b''), (pakfile.RAW, b'types')])
        self.assertEqual(pakfile.read_packet(pak, 1), b'')
        self.assertEqual(pakfile.read_packet(pak, 2), b'types')
        out = pakfile.replace_packet(pak, 1, b'now longer')
        self.assertEqual(pakfile.read_packet(out, 1), b'now longer')
        self.assertEqual(pakfile.read_packet(out, 2), b'types')

    def test_a_short_zlib_packet_is_an_error(self):
        pak = make_pak([(pakfile.RAW, b'x'), (pakfile.RAW, b'ab')])
        table = list(struct.unpack_from('<2I', pak, 8))
        table[1] |= pakfile.ZLIB << pakfile.TYPE_SHIFT
        pak = pak[:8] + struct.pack('<2I', *table) + pak[16:]
        with self.assertRaises(pakfile.PakError):
            pakfile.read_packet(pak, 1)

    def test_a_packet_past_the_table_is_an_error(self):
        with self.assertRaises(pakfile.PakError):
            pakfile.read_packet(make_pak([(pakfile.RAW, b'x')]), 1)
        with self.assertRaises(pakfile.PakError):
            pakfile.packet_count(b'\xce\xfa\xed\xfe\x04\x00\x00\x00')


class Objects(unittest.TestCase):
    def test_placed_objects_go_after_the_maps_own(self):
        pak = make_pak([(pakfile.RAW, b'terrain'), (pakfile.ZLIB, object_list(TREE, ROCK)),
                        (pakfile.ZLIB, b'move')])
        out = pakfile.add_objects(pak, [SHIP])
        objs = pakfile.objects(out)
        self.assertEqual(objs[:2], [TREE, ROCK])
        self.assertEqual(objs[2], (627, -1024.0, -9800.0, 0.0, 180.0, 0, -1, pakfile.NO_PARENT, 0, 0))
        self.assertEqual(pakfile.read_packet(out, 2), b'move')

    def test_an_object_list_shorter_than_its_count_is_an_error(self):
        pak = make_pak([(pakfile.RAW, b'x'), (pakfile.RAW, struct.pack('<i', 3) + b'\0' * 40)])
        with self.assertRaises(pakfile.PakError):
            pakfile.objects(pak)
        with self.assertRaises(pakfile.PakError):
            pakfile.add_objects(pak, [SHIP])


class Types(unittest.TestCase):
    def test_building_types_are_the_class_1_packets_by_name(self):
        fit = '[ObjectClass]\r\nl ObjectTypeNum=%d\r\n\r\n[ObjectType]\r\nst Name="%s"\r\n'
        pak = make_pak([(pakfile.RAW, (fit % (1, 'KuritaDropship')).encode()),
                        (pakfile.RAW, (fit % (21, 'CannonTurret')).encode()),
                        (pakfile.NUL, b''),
                        (pakfile.RAW, (fit % (1, 'Hangar')).encode())])
        self.assertEqual(pakfile.building_types(pak), {0: 'KuritaDropship', 3: 'Hangar'})


if __name__ == '__main__':
    unittest.main()
