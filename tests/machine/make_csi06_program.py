#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate a native 65C816 boot ROM fixture from explicit register writes.
Every store/load runs through the byte bus. No emulator calls from the guest.
--asm emits the corresponding readable assembly listing."""
import sys
from csi06_boot import image, listing, emit, imm, long, store, boot
boot()
# Same memory signature workload as CSI-03, relocated after boot.
loop=len(image)
store(0x020000,0x1234)
long(0xaf,"LDA",0x020000)
imm(0x49,"EOR",0xa55a)
long(0x8f,"STA",0x020002)
long(0xaf,"LDA",0x020002)
imm(0xc9,"CMP",0xb76e)
emit("BNE fail",0xd0,2)
emit("BRA loop",0x80,(loop-len(image)-2)&255)
emit("fail: STP",0xdb)
assert len(image)<4096
print("\n".join(listing if "--asm" in sys.argv else (f"{b:02x}" for b in image)))
