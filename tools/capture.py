#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Reads the benchmark's serial output until DONE, saves the log and the samples.

  python3 tools/capture.py <port> <log> [seconds] [host speak program]

With the host program, the samples are compared with the ones made on this computer."""
import array, base64, math, os, subprocess, sys, tempfile, time, wave
import serial

port, log = sys.argv[1:3]
limit = float(sys.argv[3]) if len(sys.argv) > 3 else 60
host = sys.argv[4] if len(sys.argv) > 4 else None
s = serial.Serial()
s.port, s.baudrate, s.timeout = port, 115200, 1
s.dtr = s.rts = False
s.open()
s.rts = True; time.sleep(.1); s.rts = False  # reset
text, pcm, done, end = None, bytearray(), [], time.time() + limit
with open(log, "w", encoding="utf-8") as f:
    while time.time() < end:
        try:
            line = s.readline().decode("utf-8", "replace").rstrip()
        except serial.SerialException:  # the USB port of the S3 disappears during a reset
            s.close(); time.sleep(.5)
            try: s.open()
            except serial.SerialException: pass
            continue
        if line.startswith("PCM "): pcm += base64.b64decode(line[4:]); continue
        if line.startswith("TEXT "): text, pcm = line[5:], bytearray()
        if line.startswith("END") and text: done.append((text, bytes(pcm)))
        if line: print(line); f.write(line + "\n")
        if line.startswith("DONE"): break
    else: print("no DONE within the time")
for i, (t, b) in enumerate(done):
    with wave.open(f"{log}.{i}.wav", "wb") as w: w.setparams((1, 2, 24000, 0, "NONE", "")); w.writeframes(b)
    if not host: continue
    out = os.path.join(tempfile.gettempdir(), f"mame_host_{os.getpid()}.wav")
    subprocess.run([host, "-o", out, t], check=True, capture_output=True)
    with wave.open(out) as w: h = array.array("h", w.readframes(w.getnframes()))
    os.unlink(out)
    d = array.array("h", b)
    if len(h) != len(d): print(f"{t}: {len(d)} samples, host {len(h)}"); continue
    e = sum((x - y) ** 2 for x, y in zip(h, d)); p = sum(x * x for x in h)
    print(f"{t}: {len(d)} samples, SNR against the host {10 * math.log10(p / e) if e else math.inf:.1f} dB, largest difference {max(abs(x - y) for x, y in zip(h, d))}")
