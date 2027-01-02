#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Native 65C816 boot and finite unrolled position animation.
No additional CPU instructions, host register writes, or timing shortcuts."""
import sys
from csi06_boot import image, listing, emit, imm, long, store, check, reg, boot
boot()
check(0x080128,1)
# First lit frame keeps CSI-05's original position. Next 59 frames form a
# 60-frame closed diamond path, with a 4-pixel step on each axis.
x,y=136,112
for frame in range(1,60):
    dx,dy=[(4,-4),(4,4),(-4,4),(-4,-4)][(frame-1)//15]
    x+=dx;y+=dy
    reg(0x110,x)
    reg(0x112,y)
    reg(0x106,4)
    poll=len(image)
    long(0xaf,"LDA",0x080104)
    imm(0xc9,"CMP",6)
    emit("BNE poll",0xd0,(poll-len(image)-2)&255)
# Same diagnostic workload, continuously executed after last commit.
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
