#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate a native 65C816 boot ROM fixture from explicit register writes.
Every store/load runs through the byte bus. No emulator calls from the guest.
--asm emits the corresponding readable assembly listing."""
image = []
listing = []
def emit(text, *data):
    listing.append(f"{0xe000+len(image):04X}  {text}")
    image.extend(data)
def imm(op, mnemonic, value):
    emit(f"{mnemonic} #${value:04X}", op, value&255, value>>8)
def long(op, mnemonic, addr):
    emit(f"{mnemonic} ${addr:06X}", op, addr&255, (addr>>8)&255, addr>>16)
def store(addr, value):
    imm(0xa9, "LDA", value&65535)
    long(0x8f, "STA", addr)
def check(addr,value):
    long(0xaf,"LDA",addr)
    imm(0xc9,"CMP",value)
    emit("BNE fail",0xd0,2)
    emit("BRA ok",0x80,1)
    emit("fail: STP",0xdb)
    listing.append("      ok:")
def reg(offset,value): store(0x080000+offset,value)
def rgb(r,g,b): return ((r>>3)<<10)|((g>>3)<<5)|(b>>3)
def pal(bank,index,r,g,b): reg(0x200+2*(bank*16+index),rgb(r,g,b))

def boot(wait=True, projectile=False, enemies=False, title=False, enable=True):
    emit("CLC",0x18)
    emit("XCE",0xfb)
    emit("REP #$30",0xc2,0x30)
    check(0x080100,0x4252)
    check(0x080102,1)
    # Physical page numbers (512 16-bit words/page). Two pages per tile row.
    reg(0x108,0x2000//512)
    reg(0x10a,0x9000//512)
    reg(0x10c,12)
    reg(0x10e,0xd000//512)
    for i,(x,y,bank,h,v) in enumerate([(136,112,10,0,0),(148,116,11,1,0),(292,78,12,0,1),(-5,142,13,0,0)]):
        if projectile and i==1: x,y,h=136,-16,0
        if enemies and i==2: x,y,h,v=96,52,0,0
        if enemies and i==3: x,y,h,v=124,88,0,0
        if title: y=-16
        reg(0x110+i*6,x)
        reg(0x112+i*6,y)
        reg(0x114+i*6,0x100|(i<<6)|(v<<5)|(h<<4)|bank)
    for b in range(1,4):
        pal(b,1,8+8*b,8+8*b,32+16*b)
        pal(b,2,16+8*b,16+8*b,48+16*b)
        pal(b,3,184,216,248)
    pal(4,1,16,16,40);pal(4,2,48,40,104);pal(4,3,64,48,128)
    pal(5,1,152,64,104);pal(5,2,216,112,112);pal(5,3,248,184,120)
    pal(5,4,112,48,104);pal(5,5,248,216,144)
    pal(6,1,248,80,112);pal(6,2,248,144,72);pal(6,3,248,224,96)
    pal(6,4,96,224,160);pal(6,5,80,192,248);pal(6,6,160,128,248);pal(6,7,208,224,248)
    pal(7,1,40,24,80);pal(7,2,160,88,176);pal(7,3,88,48,128);pal(8,1,176,224,232)
    for b in range(10,14):
        pal(b,1,128+24*(b-10),216-32*(b-10),232);pal(b,2,64,104,152)
        pal(b,3,248,248,232);pal(b,4,248,144,56)
    check(0x080108,0x2000//512)
    check(0x080200+2*(6*16+1),rgb(248,80,112))
    assert enable or not wait
    if enable: reg(0x106,1) # enable doorbell, high byte 0 padding
    if wait:
        # Poll enabled + vertical blank. No host-side enable or register mutation.
        poll=len(image)
        long(0xaf,"LDA",0x080104)
        imm(0xc9,"CMP",6)
        emit("BNE poll",0xd0,(poll-len(image)-2)&255)
        store(0x020004,0x8260)
