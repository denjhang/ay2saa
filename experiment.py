from inventory import disks,files,Path
from saa2ay import convert,save,period
from tempfile import TemporaryDirectory
from subprocess import check_output
from math import log2
from statistics import median
import os
images=list(disks())
code=dict(files(images[2][1]))['ay-saa2'][9:]
lha=dict(files(images[3][1]))['JimPow1.YM']
with TemporaryDirectory() as tmp:
    archive=Path(tmp)/'song.lzh'
    archive.write_bytes(lha[9:9+int.from_bytes(lha[1:3],'little')])
    song=check_output([os.environ['SystemRoot']+r'\System32\tar.exe','-xOf',str(archive)])
assert song[:4]==b'YM3b' and len(song)==61188
n=(len(song)-8)//14
raw=bytearray()
errors=[]
for t in range(n):
    y=song[4+t:-4:n]
    r=bytearray(32)
    r[28]=1
    for c in range(3):
        p=y[2*c]+256*(y[2*c+1]&15)
        v=y[8+c]
        if y[7]>>c&1 or not v:continue
        i=0x500+2*p
        f,o=code[i:i+2]
        assert o<8
        r[c]=17*(15 if v&16 else v&15)
        r[8+c]=f
        r[16+c//2]|=o<<(4*(c%2))
        r[20]|=1<<c
        if p:errors.append(abs(1200*log2(period(f,o)/p)))
    raw.extend(r)
Path('roundtrip.saa').write_bytes(raw)
save(raw,'roundtrip.ym')
print(n,len(errors),median(errors),sorted(errors)[int(.95*len(errors))],max(errors))
assert period(0,0)==3625
assert next(convert(bytes(32)))[7]==63
r=bytearray([255]*6+[0]*26)
r[28]=1
r[20]=63
r[21]=63
a,b=convert(r+ r)
assert a==b and a[7]==0 and a[6]==4
out=Path('roundtrip.ym').read_bytes()
assert out[34:].split(b'\0',3)[3]==b''.join(map(bytes,zip(*convert(raw))))+b'End!'
