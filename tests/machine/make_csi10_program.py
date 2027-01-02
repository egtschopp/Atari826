#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Native 65C816 joystick guest. Host supplies contacts, never coordinates."""
import sys
from csi06_boot import image,listing,emit,imm,long,store,check,reg,boot
boot(False)
check(0x08012e,1)
check(0x080132,1)
imm(0xa9,"LDA",0x1fff)
emit("TCS",0x1b)
X,Y,COUNT,WORK,JOY,FIRE=range(0x020006,0x020012,2)
for a,value in ((X,136),(Y,112),(COUNT,0),(WORK,0),(JOY,31),(FIRE,0)):
    store(a,value)
reg(0x12c,1)
reg(0x12a,1)
emit("CLI",0x58)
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
def branch(op,name):
    p=len(image);emit(name,op,0);return p
def patch(p,target=None):
    if target is None: target=len(image)
    offset=target-p-2
    assert -128<=offset<=127
    image[p+1]=offset&255
def increment(addr):
    long(0xaf,"LDA",addr);emit("CLC",0x18);imm(0x69,"ADC",1);long(0x8f,"STA",addr)
increment(WORK)
patch(branch(0x80,"BRA loop"),loop)
handler=0xe000+len(image)
listing.append(f"      IRQ handler at ${handler:04X}")
emit("PHA",0x48)
reg(0x12c,1)
check(0x080104,6)
store(0x020004,0x8260)
long(0xaf,"LDA",0x080130)
long(0x8f,"STA",JOY) # one 16-bit MMIO read, stable two-byte sample
# Fire is recognized and counted while held, not a projectile implementation.
imm(0x29,"AND",16)
skip=branch(0xd0,"BNE no fire")
increment(FIRE)
patch(skip)
def axis(addr,offset,mask,negative,positive,maximum):
    long(0xaf,"LDA",JOY);imm(0x29,"AND",mask)
    imm(0xc9,"CMP",negative)
    other=branch(0xd0,"BNE other direction")
    long(0xaf,"LDA",addr);imm(0xc9,"CMP",0)
    low=branch(0xf0,"BEQ stage")
    emit("CLC",0x18);imm(0x69,"ADC",0xfffc)
    finish=branch(0x80,"BRA stage")
    patch(other)
    imm(0xc9,"CMP",positive)
    neutral=branch(0xd0,"BNE neutral or opposite")
    long(0xaf,"LDA",addr);imm(0xc9,"CMP",maximum)
    high=branch(0xf0,"BEQ stage")
    emit("CLC",0x18);imm(0x69,"ADC",4)
    done=branch(0x80,"BRA stage")
    patch(neutral);long(0xaf,"LDA",addr)
    for p in (low,finish,high,done):patch(p)
    long(0x8f,"STA",addr);long(0x8f,"STA",0x080000+offset)
# Active low: only the opposite contact remains set for a direction.
axis(X,0x110,12,8,4,304)
axis(Y,0x112,3,2,1,184)
increment(COUNT)
reg(0x106,4)
emit("PLA",0x68);emit("RTI",0x40)
assert len(image)<4096
if "--asm" in sys.argv:
    print("\n".join(listing));print(f"FFEE  .word ${handler:04X}")
else:
    for i,b in enumerate(image):print(f"{0xe000+i:06x} {b:02x}")
    print(f"00ffee {handler&255:02x}\n00ffef {handler>>8:02x}")
