"""Tiny two-pass assembler for exactly this diagnostic's instruction subset."""
import re,sys,pathlib
source=pathlib.Path(__file__).with_name('program.asm')
labels={};ops=[];pc=0
for line in source.read_text().splitlines():
    line=line.split(';',1)[0].strip()
    if not line:continue
    if ':' in line:
        label,line=line.split(':',1);labels[label.strip()]=pc;line=line.strip()
    if not line:continue
    op,*arg=line.split();arg=arg[0] if arg else ''
    if op=='.org':pc=int(arg[1:],16);origin=pc;continue
    size=1 if op in ('CLC','XCE','STP') else 2 if op in ('REP','BNE','BRA') else 3 if arg.startswith('#') else 4
    ops.append((pc,op,arg,size));pc+=size
image=[]
for pc,op,arg,size in ops:
    opcode={'CLC':0x18,'XCE':0xfb,'STP':0xdb,'REP':0xc2,'BNE':0xd0,'BRA':0x80,'EOR':0x49,'CMP':0xc9,'STA':0x8f,'LDA':0xa9 if arg.startswith('#') else 0xaf}[op]
    image.append(opcode)
    if op in ('BNE','BRA'):
        delta=labels[arg]-(pc+2);assert -128<=delta<=127;image.append(delta&255)
    elif size>1:
        value=int(arg.lstrip('#$'),16)
        image.extend((value>>(8*i))&255 for i in range(size-1))
assert origin==0xe000 and len(image)==34
print('\n'.join(f'{x:02x}' for x in image))
