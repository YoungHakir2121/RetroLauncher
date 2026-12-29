import contextlib
import io
import os
import runpy
import struct
import tempfile
import unittest


AUDITOR = runpy.run_path(os.path.join(os.path.dirname(__file__), "..",
                                      "tools", "verify-pe.py"))


def make_pe(machine=0x14C, subsystem=(5, 1)):
    pe_offset = 0x80
    header = bytearray(pe_offset + 4 + 20 + 224)
    header[:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, pe_offset)
    header[pe_offset:pe_offset + 4] = b"PE\0\0"
    file_header = pe_offset + 4
    struct.pack_into("<HHIIIHH", header, file_header, machine, 0, 0, 0, 0, 224, 0)
    optional = file_header + 20
    struct.pack_into("<H", header, optional, 0x10B)
    struct.pack_into("<HH", header, optional + 48, *subsystem)
    struct.pack_into("<I", header, optional + 60, 0x200)
    struct.pack_into("<I", header, optional + 92, 16)
    return bytes(header)


class PEAuditTests(unittest.TestCase):
    def run_audit(self, contents):
        with tempfile.NamedTemporaryFile(delete=False) as executable:
            executable.write(contents)
            path = executable.name
        try:
            with contextlib.redirect_stdout(io.StringIO()):
                AUDITOR["verify"](path)
        finally:
            os.unlink(path)

    def test_accepts_x86_pe32_with_xp_subsystem(self):
        self.run_audit(make_pe())

    def test_rejects_non_x86(self):
        with self.assertRaisesRegex(AUDITOR["InvalidPE"], "i386"):
            self.run_audit(make_pe(machine=0x8664))

    def test_rejects_newer_subsystem(self):
        with self.assertRaisesRegex(AUDITOR["InvalidPE"], "subsystem"):
            self.run_audit(make_pe(subsystem=(6, 0)))

    def test_rejects_non_pe_input(self):
        with self.assertRaisesRegex(AUDITOR["InvalidPE"], "DOS header"):
            self.run_audit(b"not a PE file")


if __name__ == "__main__":
    unittest.main()
