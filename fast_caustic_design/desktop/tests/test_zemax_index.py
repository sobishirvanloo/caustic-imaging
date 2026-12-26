"""Check GetIndex interop without starting OpticStudio."""
import sys
import unittest
from types import SimpleNamespace
from unittest.mock import patch

from desktop import build_caustic_project as builder


class IndexTest(unittest.TestCase):
    def read(self, value, count=1, paired=False):
        def get_index(row, size, buffer):
            self.assertEqual((row, size, len(buffer)), (2, 1, 1))
            if paired:
                return count, [value]
            buffer[0] = value
            return count

        system = SimpleNamespace(Array={float: lambda n: [0.] * n}, Double=float)
        with patch.dict(sys.modules, {'System': system}):
            return builder.lens_index(SimpleNamespace(GetIndex=get_index), 1)

    def test_explicit_buffer(self):
        self.assertEqual(self.read(1.55), 1.55)
        self.assertEqual(self.read(1.54, paired=True), 1.54)

    def test_reject_failed_read(self):
        with self.assertRaises(RuntimeError):
            self.read(1.55, count=0)
        for bad in (float('nan'), 0., 1.):
            with self.assertRaises(RuntimeError):
                self.read(bad)
