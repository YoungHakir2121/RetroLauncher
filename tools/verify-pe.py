#!/usr/bin/env python3
"""Verify basic PE32/x86 and XP subsystem constraints and list imports."""

import struct
import sys

ALLOWED_DLLS = {
    "kernel32.dll", "user32.dll", "gdi32.dll", "comctl32.dll",
    "comdlg32.dll", "shell32.dll", "ole32.dll", "advapi32.dll",
    "ws2_32.dll", "iphlpapi.dll", "msvcrt.dll",
}


class InvalidPE(Exception):
    pass


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def cstring(data, offset, limit=4096):
    end = data.find(b"\0", offset, min(len(data), offset + limit))
    if end < 0:
        raise InvalidPE("unterminated string")
    return data[offset:end].decode("ascii", "strict")


def verify(path):
    with open(path, "rb") as stream:
        data = stream.read()
    if len(data) < 64 or data[:2] != b"MZ":
        raise InvalidPE("missing DOS header")
    pe_offset = u32(data, 0x3C)
    if pe_offset < 0x40 or pe_offset > len(data) - 24:
        raise InvalidPE("invalid PE offset")
    if pe_offset + 24 > len(data) or data[pe_offset:pe_offset + 4] != b"PE\0\0":
        raise InvalidPE("missing PE signature")
    file_header = pe_offset + 4
    machine = u16(data, file_header)
    section_count = u16(data, file_header + 2)
    optional_size = u16(data, file_header + 16)
    optional = file_header + 20
    if machine != 0x14C:
        raise InvalidPE("PE machine is not i386")
    if u16(data, optional) != 0x10B:
        raise InvalidPE("optional header is not PE32")
    subsystem_version = (u16(data, optional + 48), u16(data, optional + 50))
    if subsystem_version > (5, 1):
        raise InvalidPE("subsystem version exceeds Windows XP 5.1")

    section_table = optional + optional_size
    sections = []
    for index in range(section_count):
        section = section_table + index * 40
        virtual_size = u32(data, section + 8)
        virtual_address = u32(data, section + 12)
        raw_size = u32(data, section + 16)
        raw_offset = u32(data, section + 20)
        sections.append((virtual_address, max(virtual_size, raw_size), raw_offset, raw_size))

    def rva_offset(rva):
        if rva < u32(data, optional + 60):
            return rva
        for va, size, raw, raw_size in sections:
            if va <= rva < va + size:
                delta = rva - va
                if delta >= raw_size:
                    raise InvalidPE("RVA points outside raw section data")
                return raw + delta
        raise InvalidPE("RVA does not map to file data")

    directory_count = u32(data, optional + 92)
    imports_rva = u32(data, optional + 96 + 8) if directory_count >= 2 else 0
    imports = []
    if imports_rva:
        descriptor = rva_offset(imports_rva)
        while True:
            if descriptor + 20 > len(data):
                raise InvalidPE("truncated import directory")
            original_thunk, _, _, name_rva, first_thunk = struct.unpack_from(
                "<IIIII", data, descriptor
            )
            if not any((original_thunk, name_rva, first_thunk)):
                break
            dll = cstring(data, rva_offset(name_rva)).lower()
            if dll not in ALLOWED_DLLS:
                raise InvalidPE("unapproved imported DLL: " + dll)
            thunk_rva = original_thunk or first_thunk
            thunk = rva_offset(thunk_rva)
            functions = []
            while True:
                if thunk + 4 > len(data):
                    raise InvalidPE("truncated import thunk")
                value = u32(data, thunk)
                if value == 0:
                    break
                if value & 0x80000000:
                    functions.append("ordinal:" + str(value & 0xFFFF))
                else:
                    functions.append(cstring(data, rva_offset(value) + 2))
                thunk += 4
            imports.append((dll, functions))
            descriptor += 20

    print("PE machine: i386 (0x014c)")
    print("PE format: PE32")
    print("Subsystem version: %d.%d" % subsystem_version)
    for dll, functions in imports:
        print(dll + ": " + ", ".join(functions))


if __name__ == "__main__":
    try:
        if len(sys.argv) != 2:
            raise InvalidPE("usage: verify-pe.py <executable>")
        verify(sys.argv[1])
    except (OSError, InvalidPE, struct.error, UnicodeError) as error:
        print("FAIL:", error, file=sys.stderr)
        sys.exit(1)
