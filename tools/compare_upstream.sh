#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# Compares symbols and pitch for many texts with the original.
#   tools/compare_upstream.sh <mame-tts dir> <dump_text> <work dir> [lines] [seed]
# A few differences come from rounding to 16 bits (docs/testing.md): 1 in 1000 may differ.
set -e
here=$(dirname "$0"); mkdir -p "$3"
node "$here/make_corpus.mjs" "${4:-3000}" "${5:-1}" > "$3/lines.txt"
node "$here/export_reference.mjs" "$1" text "$3/lines.txt" "$3/want.jsonl"
"$2" "$here/../models" "$3/lines.txt" > "$3/got.jsonl"
python3 "$here/compare_text.py" "$3/want.jsonl" "$3/got.jsonl" 10 | tee "$3/result.txt" || true
tail -1 "$3/result.txt" | awk '{ exit !($1 > 0 && $3 * 1000 <= $1) }'
