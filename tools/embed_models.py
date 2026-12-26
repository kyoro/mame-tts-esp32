#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Writes models/*.bin as C arrays to src/models/*.inc, for toolchains that cannot embed files."""
import pathlib, struct

root = pathlib.Path(__file__).resolve().parent.parent
for f in sorted((root / "models").glob("*.bin")):
    d = f.read_bytes()
    words = struct.unpack(f"<{(len(d) + 3) // 4}I", d.ljust((len(d) + 3) // 4 * 4, b"\0"))
    lines = [",".join(f"0x{w:x}" for w in words[i:i + 16]) for i in range(0, len(words), 16)]
    out = root / "src/models" / (f.stem + ".inc")
    out.write_text(f"// {len(d)} bytes of models/{f.name}, written by tools/embed_models.py\n" + ",\n".join(lines) + "\n")
    print(out.relative_to(root), out.stat().st_size)
