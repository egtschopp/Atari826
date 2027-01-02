#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""CSI-18 native sprite artwork block move on the CSI-17 guest. Host supplies contacts only."""
import sys
from csi06_boot import image,listing,emit,imm,long,store,check,reg,boot
boot(False, projectile=True, enemies=True, title=True, enable=False)
check(0x08012e,1)
check(0x080132,1)
imm(0xa9,"LDA",0x1fff)
emit("TCS",0x1b)
X,Y,COUNT,WORK,JOY,FIRE,PX,PY,SHOTS=range(0x020006,0x020018,2)
EX0,EY0,CD0,EX1,EY1,CD1,HITS,DAMAGE,TEMP=range(0x020018,0x02002a,2)
for a,value in ((EX0,96),(EY0,0xfff0),(CD0,0),(EX1,124),(EY1,0xfff0),(CD1,0),(HITS,0),(DAMAGE,0),(TEMP,0),(X,136),(Y,0xfff0),(COUNT,0),(WORK,0),(JOY,31),(FIRE,0),(PX,136),(PY,0xfff0),(SHOTS,0)):
    store(a,value)
# BG1 row zero map entries in byte-addressed guest RAM.
# Existing bank 6, atlas IDs 0..9. Score +100, wraps at 10000.
THOUSANDS,HUNDREDS,LIVES=0x12002,0x12004,0x12010
HIGH_THOUSANDS,HIGH_HUNDREDS=0x1201c,0x1201e
seed=0x6009 if "--edge" in sys.argv else 0x6000
LAST_HIT,LAST_DAMAGE=0x02002a,0x02002c
MODE,RESET_HUD,HUD_DEAD,RESTARTS=range(0x02002e,0x020036,2)
MESSAGE=[(0x17000+2*i,0x8000|v) for i,v in zip((5,6,7,8,10,11,12,13),(1,2,3,4,5,6,4,7))]
TITLE=[(0x17000+2*i,0x8000|v) for i,v in zip((5,6,7,8,9,11,12,13,14),(8,7,4,9,9,10,11,7,4))]
for a,v in ((THOUSANDS,0x6000),(HUNDREDS,seed),(LIVES,0x6003),
            (HIGH_THOUSANDS,0x6000),(HIGH_HUNDREDS,seed),
            (LAST_HIT,0),(LAST_DAMAGE,0),(MODE,3),(RESET_HUD,0),(HUD_DEAD,2),(RESTARTS,0)):
    store(a,v)
for a,v in TITLE: store(a,v)
# Four 16x16 INDEX4 sprites, stored as read-only guest asset bytes.
# The CPU moves them to the poisoned graphics destination before enable.
def sprite(id,x,y):
    if id==1:
        return (3 if y<5 else 4) if x in (7,8) and 2<=y<=13 else 0
    if id>=2:
        if not (2<=x<=13 and 3<=y<=12): return 0
        if x in (2,13) or y in (3,12): return 3
        return 4 if x in (5,10) and 6<=y<=9 else id-1
    d=abs(x-7)
    if 1<=y<8 and d<=y//2: return 3 if d==0 else 1
    if 8<=y<12 and d<=6: return 2 if d<3 else 1
    if 12<=y<15 and d<=2 and (x+y)%2: return 4
    return 0
groups={}
assets=bytearray()
for y in range(16):
    for id in range(4):
        for w in range(4):
            p=[sprite(id,w*4+k,y) for k in range(4)]
            word=p[0]<<4|p[1]|p[2]<<12|p[3]<<8
            address=2*(0xd000+y*16+id*4+w)
            groups.setdefault(word,[]).append(address)
            assets.extend((word&255,word>>8))
assert sum(map(len,groups.values()))==256
assert len(assets)==512
listing.append("      copy guest asset table $030000 to $01A000")
imm(0xa2,"LDX",0)
imm(0xa0,"LDY",0xa000)
imm(0xa9,"LDA",len(assets)-1)
emit("MVN source $03, destination $01",0x54,0x01,0x03)
# Read back one nonzero word for each sprite using the existing boot check.
for id in range(4):
    address,word=next((a,v) for v,aa in groups.items() if v for a in aa
                      if ((a//2-0xd000)%16)//4==id)
    check(address,word)
reg(0x106,1)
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
def stage_and_return():
    for addr,offset in ((X,0x110),(Y,0x112),(PX,0x116),(PY,0x118),(EX0,0x11c),(EY0,0x11e),(EX1,0x122),(EY1,0x124)):
        load(addr);save(0x080000+offset)
    increment(COUNT);reg(0x106,4);emit("PLA",0x68);emit("RTI",0x40)
# Title mode 3 waits for a released fire sample, mode 4 waits for press.
# Directions and fire cannot run the gameplay path until the next IRQ.
load(MODE);cmp(3);not_waiting=branch(0xd0,"BNE not title waiting")
load(JOY);imm(0x29,"AND",16)
held=branch(0xf0,"BEQ title held fire")
store(MODE,4)
patch(held);stage_and_return()
patch(not_waiting)
load(MODE);cmp(4);not_armed=branch(0xd0,"BNE not title armed")
load(JOY);imm(0x29,"AND",16)
no_press=branch(0xd0,"BNE wait title start")
for a,v in ((Y,112),(EY0,52),(EY1,88),(MODE,0)):
    store(a,v)
patch(no_press);stage_and_return()
patch(not_armed)
# First playing IRQ publishes title removal with the committed initial poses.
# Preserve initial score (including seeded test) and session record.
load(HUD_DEAD);cmp(2);no_title=branch(0xd0,"BNE no title clear")
for a,_ in TITLE: store(a,0x8000)
store(HUD_DEAD,0)
patch(no_title)
# Reset is published one leading blank after restart, with initial poses.
load(RESET_HUD);cmp(0);no_reset=branch(0xf0,"BEQ no HUD reset")
for a,v in ((THOUSANDS,0x6000),(HUNDREDS,0x6000),(LIVES,0x6003),(RESET_HUD,0),(HUD_DEAD,0)):
    store(a,v)
for a,_ in MESSAGE: store(a,0x8000)
patch(no_reset)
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
patch(score_done)
# Compare the displayed score lexicographically, only when it changes.
# Equal/lower never writes the high score; rollover leaves the record intact.
load(THOUSANDS);cmpmem(HIGH_THOUSANDS)
lower=branch(0x90,"BCC below high score")
greater=branch(0xd0,"BNE new high score")
load(HUNDREDS);cmpmem(HIGH_HUNDREDS)
lower2=branch(0x90,"BCC below high score")
equal=branch(0xf0,"BEQ tied high score")
patch(greater)
load(THOUSANDS);save(HIGH_THOUSANDS)
load(HUNDREDS);save(HIGH_HUNDREDS)
for p in (lower,lower2,equal,no_hit):patch(p)
load(DAMAGE);cmpmem(LAST_DAMAGE);no_damage=branch(0xf0,"BEQ no life change")
save(LAST_DAMAGE)
load(LIVES);cmp(0x6000);zero=branch(0xf0,"BEQ already zero lives")
add(-1);save(LIVES)
patch(zero);patch(no_damage)
# Publish GAME OVER at the same VBLANK as hidden ship/bolt.
load(MODE);cmp(0);playing=branch(0xf0,"BEQ playing dispatch")
load(HUD_DEAD);cmp(0);message_done=branch(0xd0,"BNE message already visible")
for a,v in MESSAGE: store(a,v)
store(HUD_DEAD,1)
patch(message_done)
# Dead state: directions do nothing. A release observed after death arms
# restart; a later press starts a new game without firing that frame.
load(MODE);cmp(1);armed=branch(0xd0,"BNE armed")
load(JOY);imm(0x29,"AND",16)
held=branch(0xf0,"BEQ remain unarmed")
store(MODE,2)
patch(held)
dead_cont=branch(0x80,"BRA finish waiting")
patch(playing);play_bridge=branch(0x80,"BRA playing trampoline")
patch(dead_cont);stage_and_return()
patch(armed)
skip_bridge=branch(0x80,"BRA armed input")
patch(play_bridge);play_bridge=branch(0x80,"BRA playing trampoline")
patch(skip_bridge)
load(JOY);imm(0x29,"AND",16)
pressed=branch(0xf0,"BEQ restart")
stage_and_return()
patch(play_bridge);play_bridge=branch(0x80,"BRA playing trampoline")
patch(pressed)
# Restart all game state, not CPU, diagnostic work counter, IRQ or video.
for a,v in ((X,136),(Y,112),(PX,136),(PY,0xfff0),(EX0,96),(EY0,52),(CD0,0),(EX1,124),(EY1,88),(CD1,0),(HITS,0),(DAMAGE,0)):
    store(a,v)
# Split the restart block to keep every branch in signed 8-bit range.
skip_bridge=branch(0x80,"BRA finish restart")
patch(play_bridge);play_bridge=branch(0x80,"BRA playing trampoline")
patch(skip_bridge)
for a,v in ((TEMP,0),(FIRE,0),(SHOTS,0),(LAST_HIT,0),(LAST_DAMAGE,0),(MODE,0),(RESET_HUD,1)):
    store(a,v)
increment(RESTARTS)
skip_bridge=branch(0x80,"BRA stage reset")
patch(play_bridge);play_bridge=branch(0x80,"BRA playing trampoline")
patch(skip_bridge);stage_and_return()
patch(play_bridge)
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
    long(0x8f,"STA",addr)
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
# Fatal contact latches game over in the very update that spends last life.
# LIVES is the prior published count; DAMAGE differs only on new contact.
load(DAMAGE);cmpmem(LAST_DAMAGE);safe=branch(0xf0,"BEQ no fatal contact")
load(LIVES);cmp(0x6001);not_last=branch(0xd0,"BNE remaining lives")
store(MODE,1);store(Y,0xfff0);store(PY,0xfff0)
patch(safe);patch(not_last)
stage_and_return()
assert len(image)<4096
if "--asm" in sys.argv:
    print("\n".join(listing));print(f"FFEE  .word ${handler:04X}");print("030000  guest sprite asset table (512 bytes)")
else:
    for i,b in enumerate(image):print(f"{0xe000+i:06x} {b:02x}")
    print(f"00ffee {handler&255:02x}\n00ffef {handler>>8:02x}")
    for i,b in enumerate(assets):print(f"{0x30000+i:06x} {b:02x}")
