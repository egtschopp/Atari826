#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""CSI-13 native score/lives HUD, on the CSI-12 guest. Host supplies contacts only."""
import sys
from csi06_boot import image,listing,emit,imm,long,store,check,reg,boot
boot(False, projectile=True, enemies=True)
check(0x08012e,1)
check(0x080132,1)
imm(0xa9,"LDA",0x1fff)
emit("TCS",0x1b)
X,Y,COUNT,WORK,JOY,FIRE,PX,PY,SHOTS=range(0x020006,0x020018,2)
EX0,EY0,CD0,EX1,EY1,CD1,HITS,DAMAGE,TEMP=range(0x020018,0x02002a,2)
for a,value in ((EX0,96),(EY0,52),(CD0,0),(EX1,124),(EY1,88),(CD1,0),(HITS,0),(DAMAGE,0),(TEMP,0),(X,136),(Y,112),(COUNT,0),(WORK,0),(JOY,31),(FIRE,0),(PX,136),(PY,0xfff0),(SHOTS,0)):
    store(a,value)
# BG1 row zero map entries in byte-addressed guest RAM.
# Existing bank 6, atlas IDs 0..9. Score +100, wraps at 10000.
THOUSANDS,HUNDREDS,LIVES=0x12002,0x12004,0x12010
LAST_HIT,LAST_DAMAGE=0x02002a,0x02002c
for a,v in ((THOUSANDS,0x6009 if "--edge" in sys.argv else 0x6000),
            (HUNDREDS,0x6009 if "--edge" in sys.argv else 0x6000),
            (LIVES,0x6001 if "--edge" in sys.argv else 0x6003),
            (LAST_HIT,0),(LAST_DAMAGE,0)):
    store(a,v)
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
def load(addr): long(0xaf,"LDA",addr)
def save(addr): long(0x8f,"STA",addr)
def add(value): emit("CLC",0x18);imm(0x69,"ADC",value&65535)
def cmp(value): imm(0xc9,"CMP",value&65535)
def cmpmem(addr): long(0xcf,"CMP",addr)
# Publish counters from the preceding IRQ, whose sprite positions have
# just committed at this leading VBLANK. Next-frame map prefetch sees
# the new values at the same raster as those positions.
load(HITS);cmpmem(LAST_HIT);no_hit=branch(0xf0,"BEQ no score change")
save(LAST_HIT)
load(HUNDREDS);add(1);cmp(0x600a)
carry=branch(0xf0,"BEQ carry to thousands")
save(HUNDREDS);score_done=branch(0x80,"BRA score done")
patch(carry);store(HUNDREDS,0x6000)
load(THOUSANDS);add(1);cmp(0x600a)
no_wrap=branch(0xd0,"BNE store thousands")
imm(0xa9,"LDA",0x6000)
patch(no_wrap);save(THOUSANDS)
patch(score_done);patch(no_hit)
load(DAMAGE);cmpmem(LAST_DAMAGE);no_damage=branch(0xf0,"BEQ no life change")
save(LAST_DAMAGE)
load(LIVES);cmp(0x6000);zero=branch(0xf0,"BEQ already zero lives")
add(-1);save(LIVES)
patch(zero);patch(no_damage)
# Count sampled held fire contacts independently of actual launches.
load(JOY)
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
# Move an already active bolt; an idle bolt may launch on held fire.
# Sprite 1 is hidden at Y=-16 and uses existing 16x16 descriptor/atlas.
long(0xaf,"LDA",PY);imm(0xc9,"CMP",0xfff0)
idle=branch(0xf0,"BEQ idle projectile")
imm(0xc9,"CMP",8)
expire=branch(0x90,"BCC expire projectile")
emit("CLC",0x18);imm(0x69,"ADC",0xfff8)
move_end=branch(0x80,"BRA store projectile Y")
patch(expire);imm(0xa9,"LDA",0xfff0)
patch(move_end);long(0x8f,"STA",PY)
active_done=branch(0x80,"BRA stage projectile")
patch(idle)
long(0xaf,"LDA",JOY);imm(0x29,"AND",16)
no_fire=branch(0xd0,"BNE stage projectile")
long(0xaf,"LDA",Y);imm(0xc9,"CMP",16)
too_high=branch(0x90,"BCC stage projectile")
emit("CLC",0x18);imm(0x69,"ADC",0xfff0);long(0x8f,"STA",PY)
long(0xaf,"LDA",X);long(0x8f,"STA",PX)
increment(SHOTS)
for p in (active_done,no_fire,too_high):patch(p)
def patrol(ex,ey,cd,start,lane,step):
    load(cd);cmp(0);active=branch(0xf0,"BEQ active enemy")
    add(-1);save(cd);still=branch(0xd0,"BNE still hidden")
    store(ex,start);store(ey,lane)
    patch(still);skip=branch(0x80,"BRA end patrol")
    patch(active);load(ex);cmp(304 if step>0 else 0)
    wrap=branch(0xf0,"BEQ wrap enemy")
    add(step);done=branch(0x80,"BRA store enemy X")
    patch(wrap);imm(0xa9,"LDA",0 if step>0 else 304)
    patch(done);save(ex);patch(skip)
def collision(ex,ey,cd,lane):
    # Enemy 16x16, bolt narrow visible rectangle x+7..8, y+2..13.
    # Unsigned inclusive endpoints; all active positions are nonnegative.
    load(cd);cmp(0);active=branch(0xf0,"BEQ visible enemy")
    idle=branch(0x80,"BRA hidden enemy trampoline")
    patch(active)
    # Projectile first. At each test branch into ship-contact path on miss.
    load(PY);cmp(0xfff0);miss=[branch(0xf0,"BEQ no active bolt")]
    cmp(lane-13);miss.append(branch(0x90,"BCC bolt below minimum Y"))
    cmp(lane+14);miss.append(branch(0xb0,"BCS bolt above maximum Y"))
    load(PX);add(8);cmpmem(ex);miss.append(branch(0x90,"BCC bolt left of enemy"))
    load(PX);add(7);save(TEMP)
    load(ex);add(15);cmpmem(TEMP);miss.append(branch(0x90,"BCC bolt right of enemy"))
    store(PY,0xfff0);increment(HITS)
    hit=branch(0x80,"BRA retire enemy")
    skip_trampoline=branch(0x80,"BRA ship contact")
    patch(idle);idle_end=branch(0x80,"BRA skip hidden enemy")
    patch(skip_trampoline)
    for p in miss:patch(p)
    # Ship-contact collision is also an inclusive 16x16 AABB.
    load(Y);cmp(lane-15);safe=[branch(0x90,"BCC ship above enemy")]
    cmp(lane+16);safe.append(branch(0xb0,"BCS ship below enemy"))
    load(X);add(15);cmpmem(ex);safe.append(branch(0x90,"BCC ship left of enemy"))
    load(ex);add(15);cmpmem(X);safe.append(branch(0x90,"BCC ship right of enemy"))
    increment(DAMAGE)
    patch(hit);store(ey,0xfff0);store(cd,20)
    for p in safe:patch(p)
    patch(idle_end)
# Both enemy movements precede collision; slot order gives deterministic priority.
patrol(EX0,EY0,CD0,96,52,4)
patrol(EX1,EY1,CD1,124,88,-4)
collision(EX0,EY0,CD0,52)
collision(EX1,EY1,CD1,88)
# All four descriptors commit together, including the hidden bolt/targets.
for addr,offset in ((PX,0x116),(PY,0x118),(EX0,0x11c),(EY0,0x11e),(EX1,0x122),(EY1,0x124)):
    load(addr);save(0x080000+offset)
increment(COUNT)
reg(0x106,4)
emit("PLA",0x68);emit("RTI",0x40)
assert len(image)<4096
if "--asm" in sys.argv:
    print("\n".join(listing));print(f"FFEE  .word ${handler:04X}")
else:
    for i,b in enumerate(image):print(f"{0xe000+i:06x} {b:02x}")
    print(f"00ffee {handler&255:02x}\n00ffef {handler>>8:02x}")
