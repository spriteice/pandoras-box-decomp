"""Fixture helpers for the shared MIPS ELF32 writer."""
from struct import pack

from tools.elf_writer import DATA, RODATA, TEXT, object_file


def words(*values):
    return pack(f"<{len(values)}I", *values)
