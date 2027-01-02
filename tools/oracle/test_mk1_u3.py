"""Checks for the two fixed-bank U3 pointer directories."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from tools.oracle.rom_mk1 import voice_tables


class VoiceTables(unittest.TestCase):
    def test_shared_records(self):
        image = bytearray.fromhex('0004 0007 000000 000000 0007 0004')
        self.assertEqual(voice_tables(image,0,10,10,14),2)
        for at, value in ((1,3),(1,6),(3,4),(3,8),(11,6),(13,10)):
            with self.subTest(at=at,value=value),self.assertRaises(ValueError):
                broken = image.copy()
                broken[at] = value
                voice_tables(broken,0,10,10,14)
        for stop in (10,13,16):
            with self.assertRaises(ValueError):
                voice_tables(image,0,10,10,stop)


if __name__ == '__main__':
    unittest.main()
