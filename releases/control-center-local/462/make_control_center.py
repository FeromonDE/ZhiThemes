"""Add the local Control Center card to the tested Game Hub Local build 462."""

import argparse
import hashlib
import re
import struct
import subprocess
import tempfile
from pathlib import Path


BASE_SHA256 = "18af4a0ed9af5d3e97e9db25d911ff54261fa9f8c06b0212f9d94c4e2aa14474"
ELF_MAGIC = b"\x7fELF"
SCRIPT_START = b"/*\n * theme.js \xe2\x80\x94 HomeUI theme (PS5 9.60), run by ZhiThemes before the Home."
BUNDLE_PATH = b"/system_ex/rnps/apps/NPXS40003/application.ps.bundle"
DISPATCH = 0x30D35
ROUTE = 0x4A9C20
PROGRAM_HEADER = struct.Struct("<IIQQQQQQ")


def patch_elf(base, route, script):
    if hashlib.sha256(base).hexdigest() != BASE_SHA256:
        raise ValueError("The input must match the published Game Hub Local ELF")
    inner = base.index(ELF_MAGIC, 1)
    phoff = struct.unpack_from("<Q", base, inner + 32)[0]
    phsize, phcount = struct.unpack_from("<HH", base, inner + 54)
    header = inner + phoff
    if phsize != PROGRAM_HEADER.size or phcount != 4:
        raise ValueError("Unexpected embedded ELF program header")
    kind, flags, offset, virtual, physical, file_size, memory_size, align = PROGRAM_HEADER.unpack_from(base, header)
    if (kind, flags, offset, virtual, physical, file_size, memory_size, align) != (1, 7, 0x4000, 0, 0, 0x4A9C1A, 0x4A9C1A, 0x4000):
        raise ValueError("Unexpected executable segment")
    extension = ROUTE + len(route)
    route_start = inner + offset + ROUTE
    route_end = route_start + len(route)
    next_segment = PROGRAM_HEADER.unpack_from(base, header + phsize)
    if extension > next_segment[3] or any(base[route_start:route_end]) or not route.endswith(BUNDLE_PATH + b"cc\0"):
        raise ValueError("The extra dispatch routine does not fit the existing alignment padding")
    dispatch = inner + offset + DISPATCH
    if base[dispatch:dispatch + 5] != b"\xb8\x01\0\0\0":
        raise ValueError("Unexpected dispatcher instruction")
    begin = base.index(SCRIPT_START)
    end = base.index(b"\0", begin)
    previous_js = base[begin:end]
    anchor = b"(function () {\n  var THEME = {"
    if previous_js.count(anchor) != 1:
        raise ValueError("Unexpected embedded theme script")
    revised_js = previous_js.rstrip(b" ").replace(anchor, b"(function () {\n" + script + b"  var THEME = {")
    for match in sorted(re.finditer(rb"^  /\*(?:(?!\*/).)*\*/", previous_js, re.M | re.S), key=lambda m: len(m[0]), reverse=True):
        if len(revised_js) <= len(previous_js):
            break
        comment = match[0]
        if len(comment) >= 500 and b"ZT-" not in comment and revised_js.count(comment) == 1:
            revised_js = revised_js.replace(comment, b"  /* */", 1)
    if len(revised_js) > len(previous_js):
        raise ValueError("The new script does not fit the existing theme storage")
    revised_js = revised_js.ljust(len(previous_js), b" ")
    result = bytearray(base)
    result[begin:end] = revised_js
    result[route_start:route_end] = route
    result[dispatch:dispatch + 5] = b"\xe9" + struct.pack("<i", ROUTE - DISPATCH - 5)
    struct.pack_into("<QQ", result, header + 32, extension, extension)
    return bytes(result), revised_js


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--javascript", type=Path)
    args = parser.parse_args()
    root = Path(__file__).parent
    with tempfile.TemporaryDirectory() as dirname:
        work = Path(dirname)
        subprocess.run(["as", "--64", "-o", work / "route.o", root / "control-center-route.s"], check=True)
        subprocess.run(["ld", "-m", "elf_x86_64", "-e", "cc_route", "-Ttext", hex(ROUTE),
                        "--defsym=resume_run_script=" + hex(DISPATCH + 5), "-o", work / "route.elf", work / "route.o"], check=True)
        subprocess.run(["objcopy", "-j", ".text", "-O", "binary", work / "route.elf", work / "route.bin"], check=True)
        result, script = patch_elf(args.original.read_bytes(), (work / "route.bin").read_bytes(),
                                   (root / "control-center.js").read_bytes())
    with args.output.open("xb") as output:
        output.write(result)
    if args.javascript:
        args.javascript.write_bytes(script)


if __name__ == "__main__":
    main()
