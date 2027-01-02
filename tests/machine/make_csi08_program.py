#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate the native 65C816 IRQ-driven first-motion guest.
The only host preload is program, vector and original artwork in RAM."""
import sys
from csi06_boot import image,listing,emit,imm,long,store,check,reg,boot
boot(False)
check(0x08012e,1)
imm(0xa9,"LDA",0x1fff)
emit("TCS",0x1b)
X=0x020006;Y=0x020008;COUNT=0x02000a;WORK=0x02000c
store(X,136);store(Y,112);store(COUNT,0);store(WORK,0)
reg(0x12c,1) # clear stale startup event, if any
reg(0x12a,1) # enable VBLANK IRQ
emit("CLI",0x58)
# Useful foreground computation with independently checked RAM signatures.
loop=len(image)
store(0x020000,0x1234)
long(0xaf,"LDA",0x020000)
imm(0x49,"EOR",0xa55a)
long(0x8f,"STA",0x020002)
long(0xaf,"LDA",0x020002)
imm(0xc9,"CMP",0xb76e)
emit("BNE fail",0xd0,2)
emit("BRA work",0x80,1)
emit("fail: STP",0xdb)
long(0xaf,"LDA",WORK);emit("CLC",0x18);imm(0x69,"ADC",1);long(0x8f,"STA",WORK)
emit("BRA loop",0x80,(loop-len(image)-2)&255)
handler=0xe000+len(image)
listing.append(f"      IRQ handler at ${handler:04X}")
emit("PHA",0x48)
reg(0x12c,1)
check(0x080104,6) # VBLANK, enabled, no pending scene
store(0x020004,0x8260)
# 60th IRQ disables the source after positions 1..59 have been submitted.
long(0xaf,"LDA",COUNT)
imm(0xc9,"CMP",59)
emit("BNE move",0xd0,9)
reg(0x12a,0);emit("PLA",0x68);emit("RTI",0x40)
# Four branches select axis directions from the guest update count.
def branch(op,name):
    p=len(image);emit(name,op,0);return p
def patch(p):
    offset=len(image)-p-2
    assert -128<=offset<=127
    image[p+1]=offset&255
def axis(addr,offset,delta):
    long(0xaf,"LDA",addr);emit("CLC",0x18);imm(0x69,"ADC",delta&65535)
    long(0x8f,"STA",addr);long(0x8f,"STA",0x080000+offset)
ends=[]
for limit,dx,dy in [(15,4,-4),(30,4,4),(45,-4,4),(None,-4,-4)]:
    if limit is not None:
        imm(0xc9,"CMP",limit);skip=branch(0xb0,"BCS next segment")
    axis(X,0x110,dx);axis(Y,0x112,dy)
    if limit is not None:
        ends.append(branch(0x80,"BRA submit"));patch(skip)
for p in ends:patch(p)
long(0xaf,"LDA",COUNT);emit("CLC",0x18);imm(0x69,"ADC",1);long(0x8f,"STA",COUNT)
reg(0x106,4)
emit("PLA",0x68);emit("RTI",0x40)
assert len(image)<4096
if "--asm" in sys.argv:
    print("\n".join(listing));print(f"FFEE  .word ${handler:04X}")
else:
    # Sparse byte image for code and native IRQ vector. Address is byte address.
    for i,b in enumerate(image):print(f"{0xe000+i:06x} {b:02x}")
    print(f"00ffee {handler&255:02x}\n00ffef {handler>>8:02x}")
