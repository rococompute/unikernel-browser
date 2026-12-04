from pathlib import Path
import argparse,struct,tarfile,itertools
parser=argparse.ArgumentParser()
parser.add_argument('archive',type=Path)
parser.add_argument('output',type=Path)
args=parser.parse_args()
with tarfile.open(args.archive) as t:
 e=next(e for e in t if e.name.lstrip('./')=='opt/chromium/chrome');f=t.extractfile(e);header=f.read(64);shoff=struct.unpack_from('<Q',header,40)[0];sz,n,strings=struct.unpack_from('<HHH',header,58);f.seek(shoff);sections=[struct.unpack('<IIQQQQIIQQ',f.read(sz)) for _ in range(n)]
 def content(sec):f.seek(sec[4]);return f.read(sec[5])
 names=content(sections[strings]);rela=next(s for s in sections if names[s[0]:].split(b'\0',1)[0]==b'.rela.dyn')
 off=[a for a,k,_ in struct.iter_unpack('<QQq',content(rela)) if k==1027]
assert len(off)==1075222 and all(b>a and not(a%8 or b%8) for a,b in zip(off,off[1:]))
s=Path(__file__).with_name('contiguous.S').read_text().replace('next:\n','    mov x5,#0\nnext:\n').replace('    cmp x4,x3','    cbz x4,skip\n    add x5,x5,#1\n    cmp x4,x3').replace('    cmp x1,x2','skip:\n    cmp x1,x2').replace('    mov x0,#0','    ldr x6,=1075222\n    cmp x5,x6\n    b.ne fail\n    mov x0,#0')
a=s.index('.balign 8\npointers:');z=s.index('endptr:',a);body=[f'.balign 4096\n.zero {off[0]%4096}\npointers:\n']
for gap,group in itertools.groupby([b-a-8 for a,b in zip(off,off[1:])]+[0]):
 count=sum(1 for _ in group)
 if count>1:body.append(f'.rept {count}\n')
 body.append('.xword target\n')
 if gap:body.append(f'.zero {gap}\n')
 if count>1:body.append('.endr\n')
args.output.write_text(s[:a]+''.join(body)+s[z:])
