"""Link a complete compiler fixture, then replace part of it with cut objects."""
import os
from pathlib import Path
from tempfile import TemporaryDirectory

import classes
import elf32
import elf_writer
import hash_functions as hf
import matches as m
import proc
import unit_layout
import unit_pieces as pieces

SOURCE = Path("tests/one_unit/unit.cpp")
# Any time long past. The objects are always new, so make builds them anyway.
SOURCE_TIME = 86400


def run(*command):
    result = proc.run(command, merge=True)
    if result.returncode or result.stdout:
        raise ValueError(f"{command[0]} exited {result.returncode}: {result.stdout}")


def assembly(path, sym, code, section, flags):
    """Write original bytes as a linker input that defines the symbol at their start."""
    table = [(sym.name, 0, len(code), sym.type, sym.binding, pieces.SECTIONS[section])]
    parts = dict(code=code) if section == ".text" else dict(code=b"", rodata=code)
    path.write_bytes(elf_writer.object_file(symbols=table, data_align=m.ALIGNMENT, flags=flags, **parts))


def writable_assembly(folder, section, code):
    """Assemble a missing writable range with the same rule as a split file."""
    source = folder / f"missing{section}.s"
    body = f".space {len(code)}" if section == ".bss" else ".byte " + ", ".join(map(str, code))
    source.write_text(f'.section {section}, "wa"\n{body}\n', encoding="utf-8")
    # Make compares its clock with the time of each file. On the PC the time
    # comes from Windows and the clock from WSL, and the two differ a little.
    os.utime(source, (SOURCE_TIME, SOURCE_TIME))
    # Keep the objects in the temporary tree. Game units have fixed build paths.
    build = folder / "objects"
    path = build / source.with_suffix(".s.o")
    run("make", "-s", "UNITS=", f"BUILD={build}", path)
    return path


def exercise(compiler):
    build = hf.ROOT / "build"
    build.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=build) as tmp:
        compare(compiler, Path(tmp).relative_to(hf.ROOT))


def compare(compiler, folder):
    def compile_unit(name, *flags):
        obj = compiler._run(SOURCE, "build", folder / name, flags)
        return m.Unit(elf32.Elf(obj.read_bytes()), compiler.markers)

    full = compile_unit("full.o")
    partial = compile_unit("partial.o", "-DPARTIAL")
    swapped = compile_unit("swapped.o", "-DPARTIAL", "-DSWAPPED")
    run("mips-linux-gnu-objcopy", "-R", ".mdebug", "-R", ".reginfo",
        folder / "full.o", folder / "fixed.o")
    # Exercise the signed LO16 carry. The full link decides all section and
    # symbol addresses, including the compiler's out-of-line emission order.
    script = folder / "link.ld"
    script.write_text(f"""SECTIONS {{
  .text {m.SIGN} : {{ *(.text) }}
  .rodata : ALIGN({m.DATA_ALIGNMENT}) {{ *(.rodata) }}
  .data : ALIGN({m.DATA_ALIGNMENT}) {{ *(.data) }}
  .bss : ALIGN({m.DATA_ALIGNMENT}) {{ *(.bss) }}
  /DISCARD/ : {{ *(.reginfo .MIPS.abiflags) }}
}}
""", encoding="utf-8")

    def link(name, inputs):
        path = folder / name
        run("mips-linux-gnu-ld", "-EL", "-T", script, "-o", path, *inputs)
        run("mips-linux-gnu-objcopy", "-O", "binary", path, path.with_suffix(".bin"))
        return elf32.Elf(path.read_bytes())

    original = link("original", [folder / "fixed.o"])
    text, data = original.section(".text"), original.section(".rodata")
    functions = sorted((s for s in original.symbols if s.type == elf32.STT_FUNC),
                       key=lambda s: s.value)
    ordinary, inlines = ([s for s in functions if (s.binding == elf32.STB_WEAK) == weak]
                         for weak in (False, True))
    inline, = [s for s in inlines if s.name.startswith("twice")]
    tables = [s for s in original.symbols if s.name.startswith(classes.TABLE)]
    omitted = full.functions.keys() - partial.functions.keys()
    if (ordinary + inlines != functions or omitted & {s.name for s in inlines}
            or ordinary[-1].name not in omitted):
        raise ValueError("fixture must omit the last ordinary function and no inline one")
    callers = {name for name, part in full.functions.items()
               if any(r.name == inline.name for r in part.relocations)}
    if len(callers & omitted) != 1 or len(callers - omitted) != 1:
        raise ValueError("expected one omitted and one surviving inline user")
    symbols = {}
    segments = []
    inputs = []
    for i, func in enumerate(functions):
        start = func.value
        end = functions[i+1].value if i+1 < len(functions) else text.address + text.size
        symbols[func.name] = hf.Definition(start, True, end-start)
        path = folder / f"{start:x}.o"
        inputs.append(path)
        if func.name in partial.functions:
            segments.append(unit_layout.Segment(0, start, end, "cpp", path.stem))
        else:
            assembly(path, func, text.data[start-text.address:end-text.address], ".text", full.obj.flags)
    # Take data ranges from the full input's labels, independently of the
    # partial compile and of any address inferred from an instruction.
    # The table of the class whose first ordinary virtual the partial compile
    # omits is missing from its object, so it keeps the original bytes.
    compiled = {s.name for s in partial.obj.symbols if s.section != elf32.SHN_UNDEF}
    kept = {t.value: t for t in tables if t.name not in compiled}
    if len(kept) != 1 or not any(t.name.count("$") == 2 for t in tables if t.name in compiled):
        raise ValueError("fixture must omit one vtable and compile a secondary one")
    labels = sorted(s.value for s in full.obj.symbols if s.section == full.obj.section(".rodata").index
                    and s.type != elf32.STT_SECTION)
    for offset, end in zip(labels, labels[1:] + [data.size]):
        addr = data.address + offset
        path = folder / f"{addr:x}.o"
        inputs.append(path)
        if addr in kept:
            assembly(path, kept[addr], data.data[offset:end], ".rodata", full.obj.flags)
        else:
            segments.append(unit_layout.Segment(0, addr, data.address+end, ".rodata", path.stem))
    symbols.update((t.name, hf.Definition(t.value, False)) for t in tables)
    stop = text.address + text.size
    cut = unit_layout.Cut("fixture", range(text.address, stop+1), inlines[0].value-1, stop, segments)

    def refuse(unit, message):
        try:
            pieces.Plan(unit, cut, symbols)
        except ValueError as error:
            if message not in str(error):
                raise
        else:
            raise ValueError(f"fixture accepted, expected: {message}")

    unused, = partial.functions.keys() - full.functions.keys()
    refuse(partial, f"add {unused} with address")
    cut.dropped = frozenset([unused])
    refuse(swapped, "out of order")
    complete = pieces.Plan(full, cut, symbols)
    writable = (".data", ".bss")
    for key in writable:
        section = original.section(key)
        items = [c for c in complete.constants if c.section == key]
        missing, = [c for c in items if c.first in omitted]
        if not missing.offset % m.DATA_ALIGNMENT or missing in (items[0], items[-1]):
            raise ValueError(f"fixture must omit an interior {key} item off a 16-byte boundary")
        for item, end in zip(items, [c.offset for c in items[1:]] + [section.size]):
            if item == missing:
                inputs.append(writable_assembly(folder, key, section.data[item.offset:end]))
            else:
                addr = section.address + item.offset
                path = folder / f"{addr:x}.o"
                inputs.append(path)
                segments.append(unit_layout.Segment(0, addr, section.address+end, key, path.stem))

    plan = pieces.Plan(partial, cut, symbols)
    plan.derive(original)
    for key in writable:
        section = original.section(key)
        if not any(c.address != section.address + c.offset for c in plan.constants if c.section == key):
            raise ValueError(f"fixture must shift {key} offsets in the partial compile")
    strings = {pieces.string_bytes(c): c for c in plan.constants}
    shared, near, far = (strings[text] for text in
                         (b"shared string\0", b"near string\0", b"far string\0"))
    if (near.offset + m.SIGN) >> 16 == (far.offset + m.SIGN) >> 16 or near.users[-1][0] != far.first:
        raise ValueError("fixture must load strings with different high halves in one function")
    first, = [c for c in complete.constants
              if pieces.string_bytes(c) == pieces.string_bytes(shared)]
    expected = data.address + first.offset
    if (first.first not in omitted or shared.address != expected or first.offset == shared.offset
            or len({n for n, _ in shared.users}) != 2):
        raise ValueError("shared string lost its omitted first user's address")
    floats = [c for c in plan.constants if c.section == ".rodata"
              and c.symbol.type == elf32.STT_OBJECT and not c.exported]
    if (len(floats) != 2 or floats[0].part.code != floats[1].part.code
            or floats[0].address == floats[1].address or not all(c.users for c in floats)
            or not any(not c.users for c in plan.constants)
            or not any(c.part.relocations for c in plan.constants)):
        raise ValueError("fixture lost duplicate floats, unused literal or switch table")
    placed = plan.place()
    for seg in segments:
        path = folder / f"{seg.name}.o"
        path.write_bytes(pieces.object_file(placed, seg, symbols))
    rebuilt = link("rebuilt", inputs)
    for key in writable:
        before, after = original.section(key), rebuilt.section(key)
        if (before.address, before.size) != (after.address, after.size):
            raise ValueError(f"{key} address or size changed after relinking")
    location, = [s.value for s in rebuilt.symbols if s.name == inline.name]

    def at(section, addr, size):
        start = addr - section.address
        return section.data[start:start+size]

    value = pieces.string_bytes(shared)
    if not value or at(rebuilt.section(".rodata"), expected, len(value)) != value:
        raise ValueError("shared string missing at its original address after linking")
    if (location != inline.value or at(text, inline.value, inline.size)
            != at(rebuilt.section(".text"), inline.value, inline.size)):
        raise ValueError("inline function moved from its original address")
    if (folder / "rebuilt.bin").read_bytes() != (folder / "original.bin").read_bytes():
        raise ValueError("fixture image differs after cutting and relinking")
    print(f"one unit: {len(placed.functions)} functions, {len(placed.dropped)} dropped, "
          f"{len(plan.constants)} constants, {len(tables)-len(kept)} vtables, "
          "shared string, 32 KB pool, local statics, inline placement, swapped order and linked image passed")
