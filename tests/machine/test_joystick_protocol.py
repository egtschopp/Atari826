#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Exercise real frame-by-frame pipe exchange, not a simulated host decoder."""
import importlib.util
import pathlib
import subprocess
import sys

runner, fixture, contacts, expected, output, frontend = map(pathlib.Path, sys.argv[1:])
spec = importlib.util.spec_from_file_location("atari826_play", frontend)
ui = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ui)
assert ui.contact_mask(set()) == 0
assert ui.contact_mask({"Up", "Left", "space"}) == 21
assert ui.contact_mask({"Left", "Right"}) == 12
assert ui.contact_mask({"ignored"}) == 0
sequence = contacts.read_bytes()
with subprocess.Popen([str(runner), str(fixture), str(len(sequence)), "0", "--joystick"],
                      stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
    with output.open("wb") as out:
        for contact in sequence:
            proc.stdin.write(bytes([contact]))
            proc.stdin.flush()
            out.write(ui.read_frame(proc.stdout))
    proc.stdin.close()
    assert proc.stdout.read() == b""
    assert proc.wait(timeout=10) == 0
stream = output.read_bytes()
assert len(stream) == len(sequence)*ui.FRAME_SIZE
assert stream[:ui.FRAME_SIZE] == bytes(ui.FRAME_SIZE)
assert stream[ui.FRAME_SIZE:] == expected.read_bytes()
for data in (b"", b"\x20"):
    r = subprocess.run([str(runner),str(fixture),"1","0","--joystick"],
                       input=data, capture_output=True, timeout=10)
    assert r.returncode==2 and not r.stdout and b"joystick" in r.stderr
print("PASS lockstep host contact/frame protocol, keyboard mapping, invalid/truncated contacts")
