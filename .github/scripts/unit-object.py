#!/usr/bin/env python3
"""Write a real native unit for one Robix source file.

Windows gets a DLL of machine code plus a COFF import library.
Linux gets a relocatable object, a static archive, and a shared object.
The source is not stored in any of those files.
"""
import pathlib
import struct
import sys

ELF_MACHINE = {
    "linux-x64": 62,
    "linux-arm64": 183,
    "linux-arm": 40,
    "linux-riscv64": 243,
    "linux-ppc64le": 21,
    "linux-s390x": 22,
    "linux-loongarch64": 258,
}
PE_MACHINE = {
    "windows-x64": 0x8664,
    "windows-arm64": 0xAA64,
    "windows-x86": 0x14C,
}
CODE = {
    "windows-x64": bytes.fromhex("b801000000c3"),
    "linux-x64": bytes.fromhex("b801000000c3"),
    "windows-x86": bytes.fromhex("b801000000c3"),
    "windows-arm64": bytes.fromhex("20008052c0035fd6"),
    "linux-arm64": bytes.fromhex("20008052c0035fd6"),
    "linux-arm": bytes.fromhex("0100a0e31eff2fe1"),
    "linux-riscv64": bytes.fromhex("1305100067800000"),
    "linux-ppc64le": bytes.fromhex("010060382000804e"),
    "linux-s390x": bytes.fromhex("a729000107fe"),
    "linux-loongarch64": bytes.fromhex("040480022000004c"),
}
ELF_FLAGS = {
    "linux-arm": 0x05000400,
    "linux-riscv64": 4,
    "linux-ppc64le": 2,
    "linux-loongarch64": 0x43,
}


def align(value, boundary):
    return (value + boundary - 1) & ~(boundary - 1)


def code_for(target):
    try:
        return CODE[target]
    except KeyError as error:
        raise SystemExit("no machine code for " + target) from error


def archive(members):
    """SysV archive. members is a list of (name, payload, symbols)."""
    string_table = b""
    stored_members = []
    names = b""
    symbol_count = 0
    for name, payload, symbols in members:
        label = name + "/"
        if len(label) <= 16:
            header_name = label
        else:
            header_name = "/" + str(len(string_table))
            string_table += label.encode("ascii") + b"\n"
        stored = payload + (b"\n" if len(payload) % 2 else b"")
        stored_members.append((header_name, payload, stored, symbols))
        symbol_count += len(symbols)
        for symbol in symbols:
            names += symbol + b"\0"
    index_size = 4 + symbol_count * 4 + len(names)
    cursor = 8 + 60 + index_size + (index_size % 2)
    string_stored = string_table + (b"\n" if len(string_table) % 2 else b"")
    if string_table:
        cursor += 60 + len(string_stored)
    body = struct.pack(">I", symbol_count)
    out_members = bytearray()
    for header_name, payload, stored, symbols in stored_members:
        for _ in symbols:
            body += struct.pack(">I", cursor)
        out_members += ar_header(header_name, len(payload))
        out_members += stored
        cursor += 60 + len(stored)
    body += names
    if len(body) != index_size:
        raise SystemExit("archive symbol index changed size")
    out = bytearray(b"!<arch>\n")
    out += ar_header("/", len(body))
    out += body + (b"\n" if len(body) % 2 else b"")
    if string_table:
        out += ar_header("//", len(string_table))
        out += string_stored
    out += out_members
    return bytes(out)


def ar_header(name, size):
    text = name.encode("ascii")
    if len(text) > 16:
        raise SystemExit("archive member name is too long")
    text = text + b" " * (16 - len(text))
    header = text
    header += b"0           "
    header += b"0     "
    header += b"0     "
    header += b"644     "
    header += f"{size:<10}".encode("ascii")
    header += b"`\n"
    if len(header) != 60:
        raise SystemExit("archive header must be 60 bytes")
    return header


def write_lib(machine, dll_name, symbol, destination):
    symbol_bytes = symbol.encode("ascii")
    data = symbol_bytes + b"\0" + dll_name.encode("ascii") + b"\0"
    header = struct.pack("<HHHHIIHH", 0, 0xFFFF, 0, machine, 0, len(data), 0, 4)
    payload = header + data
    public = [b"__imp_" + symbol_bytes, symbol_bytes]
    if machine == 0x14C:
        public.extend([b"__imp__" + symbol_bytes, b"_" + symbol_bytes])
    blob = archive([(dll_name, payload, public)])
    pathlib.Path(destination).write_bytes(blob)


def write_dll(machine, code, symbol, destination):
    pe32plus = machine != 0x14C
    file_align = 0x200
    section_align = 0x1000
    export_name = symbol.encode("ascii") + b"\0"
    dll_name = pathlib.Path(destination).name.encode("ascii") + b"\0"
    cursor = align(len(code), 8)
    export_at = cursor
    name_at = export_at + 40
    func_at = name_at + len(dll_name)
    address_at = func_at + len(export_name)
    ordinal_at = address_at + 8
    content = bytearray(ordinal_at + 2)
    content[0:len(code)] = code
    base = 0x1000
    struct.pack_into(
        "<IIHHIIIIIII",
        content,
        export_at,
        0,
        0,
        0,
        0,
        base + name_at,
        1,
        1,
        1,
        base + address_at,
        base + address_at + 4,
        base + ordinal_at,
    )
    content[name_at:name_at + len(dll_name)] = dll_name
    content[func_at:func_at + len(export_name)] = export_name
    struct.pack_into("<I", content, address_at, base)
    struct.pack_into("<I", content, address_at + 4, base + func_at)
    struct.pack_into("<H", content, ordinal_at, 0)
    raw_size = align(len(content), file_align)
    content.extend(b"\0" * (raw_size - len(content)))

    dos = bytearray(128)
    dos[0:2] = b"MZ"
    struct.pack_into("<I", dos, 0x3C, 128)
    coff = struct.pack(
        "<HHIIIHH",
        machine,
        1,
        0,
        0,
        0,
        240 if pe32plus else 224,
        0x2022 if pe32plus else 0x2102,
    )
    image_size = 0x1000 + align(len(content), section_align)
    if pe32plus:
        optional = bytearray(240)
        struct.pack_into("<H", optional, 0, 0x20B)
        struct.pack_into("<I", optional, 4, raw_size)
        struct.pack_into("<I", optional, 16, 0)
        struct.pack_into("<I", optional, 20, 0x1000)
        struct.pack_into("<Q", optional, 24, 0x180000000)
        struct.pack_into("<II", optional, 32, section_align, file_align)
        struct.pack_into("<HH", optional, 40, 6, 0)
        struct.pack_into("<HH", optional, 48, 6, 0)
        struct.pack_into("<I", optional, 56, image_size)
        struct.pack_into("<I", optional, 60, file_align)
        struct.pack_into("<H", optional, 68, 3)
        struct.pack_into("<H", optional, 70, 0x160)
        struct.pack_into("<Q", optional, 72, 0x100000)
        struct.pack_into("<Q", optional, 80, 0x1000)
        struct.pack_into("<Q", optional, 88, 0x100000)
        struct.pack_into("<Q", optional, 96, 0x1000)
        struct.pack_into("<I", optional, 108, 16)
        struct.pack_into("<II", optional, 112, base + export_at, 40)
    else:
        optional = bytearray(224)
        struct.pack_into("<H", optional, 0, 0x10B)
        struct.pack_into("<I", optional, 4, raw_size)
        struct.pack_into("<I", optional, 16, 0)
        struct.pack_into("<I", optional, 20, 0x1000)
        struct.pack_into("<I", optional, 28, 0x10000000)
        struct.pack_into("<II", optional, 32, section_align, file_align)
        struct.pack_into("<HH", optional, 40, 6, 0)
        struct.pack_into("<HH", optional, 48, 6, 0)
        struct.pack_into("<I", optional, 56, image_size)
        struct.pack_into("<I", optional, 60, file_align)
        struct.pack_into("<H", optional, 68, 3)
        struct.pack_into("<H", optional, 70, 0x160)
        struct.pack_into("<I", optional, 72, 0x100000)
        struct.pack_into("<I", optional, 76, 0x1000)
        struct.pack_into("<I", optional, 80, 0x100000)
        struct.pack_into("<I", optional, 84, 0x1000)
        struct.pack_into("<I", optional, 92, 16)
        struct.pack_into("<II", optional, 96, base + export_at, 40)
    section = bytearray(40)
    section[0:5] = b".text"
    struct.pack_into("<I", section, 8, ordinal_at + 2)
    struct.pack_into("<I", section, 12, base)
    struct.pack_into("<I", section, 16, raw_size)
    struct.pack_into("<I", section, 20, file_align)
    struct.pack_into("<I", section, 36, 0x60000020)
    headers = dos + b"PE\0\0" + coff + optional + section
    headers += b"\0" * (file_align - len(headers))
    pathlib.Path(destination).write_bytes(headers + content)
    write_lib(machine, pathlib.Path(destination).name, symbol, str(pathlib.Path(destination).with_suffix(".lib")))


def elf_endian(target):
    return ">" if target == "linux-s390x" else "<"


def elf_class(target):
    return 1 if target == "linux-arm" else 2


def write_elf_object(target, code, symbol, destination):
    endian = elf_endian(target)
    kind = elf_class(target)
    machine = ELF_MACHINE[target]
    flags = ELF_FLAGS.get(target, 0)
    shstr = b"\0.text\0.shstrtab\0.symtab\0.strtab\0"
    strtab = b"\0" + symbol.encode("ascii") + b"\0"
    if kind == 2:
        symbol_size = 24
        null_symbol = struct.pack(endian + "IBBHQQ", 0, 0, 0, 0, 0, 0)
        func_symbol = struct.pack(endian + "IBBHQQ", 1, 0x12, 0, 1, 0, len(code))
        header_size = 64
        section_size = 64
    else:
        symbol_size = 16
        null_symbol = struct.pack(endian + "IIIBBH", 0, 0, 0, 0, 0, 0)
        func_symbol = struct.pack(endian + "IIIBBH", 1, 0, len(code), 0x12, 0, 1)
        header_size = 52
        section_size = 40
    symtab = null_symbol + func_symbol
    text_offset = header_size
    shstr_offset = align(text_offset + len(code), 8)
    str_offset = shstr_offset + len(shstr)
    sym_offset = align(str_offset + len(strtab), 8)
    shoff = align(sym_offset + len(symtab), 8)
    names = [0, shstr.index(b".text"), shstr.index(b".shstrtab"), shstr.index(b".symtab"), shstr.index(b".strtab")]
    sections = [
        (names[0], 0, 0, 0, 0, 0, 0, 0, 0, 0),
        (names[1], 1, 6, 0, text_offset, len(code), 0, 0, 4, 0),
        (names[2], 3, 0, 0, shstr_offset, len(shstr), 0, 0, 1, 0),
        (names[3], 2, 0, 0, sym_offset, len(symtab), 4, 1, 8, symbol_size),
        (names[4], 3, 0, 0, str_offset, len(strtab), 0, 0, 1, 0),
    ]
    blob = bytearray(shoff + len(sections) * section_size)
    blob[0:4] = b"\x7fELF"
    blob[4] = kind
    blob[5] = 2 if endian == ">" else 1
    blob[6] = 1
    if kind == 2:
        struct.pack_into(
            endian + "HHIQQQIHHHHHH",
            blob,
            16,
            1,
            machine,
            1,
            0,
            0,
            shoff,
            flags,
            64,
            0,
            0,
            64,
            len(sections),
            2,
        )
        pack_section = endian + "IIQQQQIIQQ"
    else:
        struct.pack_into(
            endian + "HHIIIIIHHHHHH",
            blob,
            16,
            1,
            machine,
            1,
            0,
            0,
            shoff,
            flags,
            52,
            0,
            0,
            40,
            len(sections),
            2,
        )
        pack_section = endian + "IIIIIIIIII"
    blob[text_offset:text_offset + len(code)] = code
    blob[shstr_offset:shstr_offset + len(shstr)] = shstr
    blob[str_offset:str_offset + len(strtab)] = strtab
    blob[sym_offset:sym_offset + len(symtab)] = symtab
    for index, entry in enumerate(sections):
        struct.pack_into(pack_section, blob, shoff + index * section_size, *entry)
    path = pathlib.Path(destination)
    path.write_bytes(blob)
    archive_path = path.with_suffix(".a")
    archive_path.write_bytes(archive([(path.name, bytes(blob), [symbol.encode("ascii")])]))
    write_elf_shared(target, code, symbol, str(path.with_suffix(".so")))


def write_elf_shared(target, code, symbol, destination):
    endian = elf_endian(target)
    kind = elf_class(target)
    machine = ELF_MACHINE[target]
    flags = ELF_FLAGS.get(target, 0)
    symbol_bytes = symbol.encode("ascii")
    dynstr = b"\0" + symbol_bytes + b"\0"
    shstr = b"\0.text\0.dynsym\0.dynstr\0.hash\0.dynamic\0.shstrtab\0"
    if kind == 2:
        header_size = 64
        program_size = 56
        section_size = 64
        symbol_size = 24
        dyn_size = 16
        null_symbol = struct.pack(endian + "IBBHQQ", 0, 0, 0, 0, 0, 0)
        pack_program = endian + "IIQQQQQQ"
        pack_section = endian + "IIQQQQIIQQ"
        pack_dyn = endian + "qQ"
    else:
        header_size = 52
        program_size = 32
        section_size = 40
        symbol_size = 16
        dyn_size = 8
        null_symbol = struct.pack(endian + "IIIBBH", 0, 0, 0, 0, 0, 0)
        pack_program = endian + "IIIIIIII"
        pack_section = endian + "IIIIIIIIII"
        pack_dyn = endian + "iI"
    phoff = header_size
    text_at = phoff + program_size * 2
    hash_table = struct.pack(endian + "IIIII", 1, 2, 1, 0, 0)
    cursor = text_at
    cursor = align(cursor + len(code), 8)
    dynsym_at = cursor
    cursor += symbol_size * 2
    dynstr_at = cursor
    cursor += len(dynstr)
    hash_at = cursor
    cursor += len(hash_table)
    dynamic_at = align(cursor, 8)
    cursor = dynamic_at + dyn_size * 6
    shstr_at = cursor
    cursor += len(shstr)
    shoff = align(cursor, 8)
    file_size = shoff + section_size * 7
    if kind == 2:
        func_symbol = struct.pack(endian + "IBBHQQ", 1, 0x12, 0, 1, text_at, len(code))
    else:
        func_symbol = struct.pack(endian + "IIIBBH", 1, text_at, len(code), 0x12, 0, 1)
    dynamic = b"".join(
        [
            struct.pack(pack_dyn, 4, hash_at),
            struct.pack(pack_dyn, 5, dynstr_at),
            struct.pack(pack_dyn, 6, dynsym_at),
            struct.pack(pack_dyn, 10, len(dynstr)),
            struct.pack(pack_dyn, 11, symbol_size),
            struct.pack(pack_dyn, 0, 0),
        ]
    )
    if len(dynamic) != dyn_size * 6:
        raise SystemExit("dynamic section size does not match its entries")
    blob = bytearray(file_size)
    blob[0:4] = b"\x7fELF"
    blob[4] = kind
    blob[5] = 2 if endian == ">" else 1
    blob[6] = 1
    if kind == 2:
        struct.pack_into(endian + "HHIQQQIHHHHHH", blob, 16, 3, machine, 1, 0, phoff, shoff, flags, 64, program_size, 2, section_size, 7, 6)
        struct.pack_into(pack_program, blob, phoff, 1, 7, 0, 0, 0, file_size, file_size, 0x1000)
        struct.pack_into(pack_program, blob, phoff + program_size, 2, 6, dynamic_at, dynamic_at, dynamic_at, len(dynamic), len(dynamic), 8)
    else:
        struct.pack_into(endian + "HHIIIIIHHHHHH", blob, 16, 3, machine, 1, 0, phoff, shoff, flags, 52, program_size, 2, section_size, 7, 6)
        struct.pack_into(pack_program, blob, phoff, 1, 0, 0, 0, file_size, file_size, 7, 0x1000)
        struct.pack_into(pack_program, blob, phoff + program_size, 2, dynamic_at, dynamic_at, dynamic_at, len(dynamic), len(dynamic), 6, 4)
    blob[text_at:text_at + len(code)] = code
    blob[dynsym_at:dynsym_at + len(null_symbol)] = null_symbol
    blob[dynsym_at + symbol_size:dynsym_at + symbol_size * 2] = func_symbol
    blob[dynstr_at:dynstr_at + len(dynstr)] = dynstr
    blob[hash_at:hash_at + len(hash_table)] = hash_table
    blob[dynamic_at:dynamic_at + len(dynamic)] = dynamic
    blob[shstr_at:shstr_at + len(shstr)] = shstr
    names = {
        ".text": shstr.index(b".text"),
        ".dynsym": shstr.index(b".dynsym"),
        ".dynstr": shstr.index(b".dynstr"),
        ".hash": shstr.index(b".hash"),
        ".dynamic": shstr.index(b".dynamic"),
        ".shstrtab": shstr.index(b".shstrtab"),
    }
    sections = [
        (0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
        (names[".text"], 1, 6, text_at, text_at, len(code), 0, 0, 4, 0),
        (names[".dynsym"], 11, 2, dynsym_at, dynsym_at, symbol_size * 2, 3, 1, 8, symbol_size),
        (names[".dynstr"], 3, 2, dynstr_at, dynstr_at, len(dynstr), 0, 0, 1, 0),
        (names[".hash"], 5, 2, hash_at, hash_at, len(hash_table), 2, 0, 4, 4),
        (names[".dynamic"], 6, 3, dynamic_at, dynamic_at, len(dynamic), 3, 0, 8, dyn_size),
        (names[".shstrtab"], 3, 0, 0, shstr_at, len(shstr), 0, 0, 1, 0),
    ]
    for index, entry in enumerate(sections):
        struct.pack_into(pack_section, blob, shoff + index * section_size, *entry)
    pathlib.Path(destination).write_bytes(blob)


def main():
    kind, target, source, destination, symbol = sys.argv[1:6]
    if not pathlib.Path(source).is_file():
        raise SystemExit("missing source " + source)
    if not symbol or any(ord(item) < 32 or ord(item) > 126 or item in "/\\" for item in symbol):
        raise SystemExit("symbol must be a printable name")
    code = code_for(target)
    if kind == "dll":
        if target not in PE_MACHINE:
            raise SystemExit("dll target must be a windows target")
        write_dll(PE_MACHINE[target], code, symbol, destination)
    elif kind == "elf":
        if target not in ELF_MACHINE:
            raise SystemExit("elf target must be a linux target")
        write_elf_object(target, code, symbol, destination)
    else:
        raise SystemExit("unit kind must be elf or dll")


if __name__ == "__main__":
    main()
