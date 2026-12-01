"""Add the Game Hub local trophy fallback to the embedded theme in build 462."""

import argparse
import hashlib
import re
from pathlib import Path


BASE_SHA256 = "47297c8327899f81bef4dd14987ac0d2181a8c937ae70bc0769e12adbcdbd613"
SCRIPT_START = b"/*\n * theme.js \xe2\x80\x94 HomeUI theme (PS5 9.60), run by ZhiThemes before the Home."
ANCHOR = b"  function afterModule(module, id) {"
HOOK_SITE = b"      observeTrophyFetch(exp, id);"
COMMENT = re.compile(rb"^  /\*(?:(?!\*/).)*\*/", re.MULTILINE | re.DOTALL)


def patch_script(original: bytes, fallback: bytes) -> bytes:
    if original.count(ANCHOR) != 1 or original.count(HOOK_SITE) != 1:
        raise ValueError("The expected theme hooks are missing or ambiguous")
    call_site = b"      try { hookHubTrace(exp, id); } catch (_) {}\n"
    patched = original.replace(ANCHOR, fallback + ANCHOR)
    patched = patched.replace(HOOK_SITE, call_site + HOOK_SITE)
    store = b"'addons-section', 'game-plan-section', 'pvu-section'"
    activities = b"'activities', ['uam-strand',"
    if patched.count(store) != 1 or patched.count(activities) != 1:
        raise ValueError("The expected section visibility rules are missing or ambiguous")
    patched = patched.replace(store, b"'addons-section', 'pvu-section'")
    patched = patched.replace(activities, b"'activities', ['game-plan-section', 'uam-strand',")

    # Keep offsets and the terminator fixed. Reclaim space only from standalone
    # explanatory comments after setup, ahead of the framework's module hooks.
    start = original.index(b"  function log(")
    end = original.index(ANCHOR)
    comments = sorted(
        COMMENT.finditer(original, start, end), key=lambda m: len(m.group()), reverse=True
    )
    for match in comments:
        if len(patched) <= len(original):
            break
        comment = match.group()
        if len(comment) < 500 or b"ZT-" in comment or patched.count(comment) != 1:
            continue
        patched = patched.replace(comment, b"  /* */", 1)
    if len(patched) > len(original):
        raise ValueError("Not enough room for the fallback code")
    return patched.ljust(len(original), b" ")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original_elf", type=Path)
    parser.add_argument("output_elf", type=Path)
    parser.add_argument("--javascript", type=Path)
    args = parser.parse_args()
    if args.original_elf.resolve() == args.output_elf.resolve() or args.output_elf.exists():
        parser.error("Choose an unused output path")
    base = args.original_elf.read_bytes()
    if hashlib.sha256(base).hexdigest() != BASE_SHA256 or base.count(SCRIPT_START) != 1:
        parser.error("Input must be the published build 462 with the expected SHA-256")
    start = base.index(SCRIPT_START)
    end = base.index(b"\0", start)
    fallback = Path(__file__).with_name("hub-trace.js").read_bytes()
    script = patch_script(base[start:end], fallback)
    args.output_elf.write_bytes(base[:start] + script + base[end:])
    if args.javascript:
        args.javascript.write_bytes(script)


if __name__ == "__main__":
    main()
