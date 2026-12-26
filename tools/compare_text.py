#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compares two outputs of export_reference.mjs text / dump_text line by line."""
import json, sys

want, got = ([json.loads(x) for x in open(p, encoding="utf-8").read().split("\n") if x] for p in sys.argv[1:3])
show = int(sys.argv[3]) if len(sys.argv) > 3 else 10
bad = 0
if len(want) != len(got):
    sys.exit(f"{len(want)} lines, got {len(got)}")
for w, g in zip(want, got):
    if w != g:
        bad += 1
        if bad <= show:
            print("text ", w["text"][:200])
            if w["kana"] != g["kana"]:
                print("  want", w["kana"][:300]); print("  got ", g["kana"][:300])
            else:
                a, b = [s["text"] for s in w["sentences"]], [s["text"] for s in g["sentences"]]
                print("  sentences differ", (a, b) if a != b else [(x["ids"], y["ids"], x["pitch"], y["pitch"]) for x, y in zip(w["sentences"], g["sentences"]) if x != y][:1])
print(f"{len(want)} lines, {bad} differ")
sys.exit(bad > 0)
