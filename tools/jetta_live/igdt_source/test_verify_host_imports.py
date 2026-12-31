"""No binaries or vehicle data needed."""
import unittest

from verify_host_imports import copy_symbols, exported, required


class LoaderSymbols(unittest.TestCase):
    def test_strong_refs_and_version_match(self):
        uses = required("""
0000      DF *UND*   00000000 (GLIBC_2.4) read
0000      DO *UND*   00000000             qt_data
0000  w   DF *UND*   00000000             optional
""")
        self.assertEqual(uses, {("read", "GLIBC_2.4"), ("qt_data", "")})
        provided = exported("""
4000  w   DF .text   00000064  GLIBC_2.4 read
4100  g   DO .bss    00000008            qt_data
""")
        self.assertFalse(uses - provided)
        self.assertNotIn(("read", "GLIBC_2.13"), provided)

    def test_not_providers(self):
        self.assertFalse(exported("""
0000      DO *UND*   00000000       missing
0000  l    D .text   00000000       local_name
1100  g   DO .data   00000008 .hidden private_name
"""))
        self.assertEqual(exported("1200 g DF .text 00000012 (GLIBC_2.4) other"),
                         {("other", "GLIBC_2.4")})

    def test_stock_data_may_be_a_copy_relocation(self):
        self.assertEqual(copy_symbols("""
00970298 R_ARM_COPY         _ZN7QObject16staticMetaObjectE
009702a8 R_ARM_GLOB_DAT     not_a_copy
"""), {"_ZN7QObject16staticMetaObjectE"})
