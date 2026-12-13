from pathlib import Path
from zipfile import ZipFile
from io import BytesIO
import hashlib,csv

def disks():
    for p in sorted(Path('.').glob('*.mgt')):
        yield p.name,p.read_bytes()
    d=Path('ZX_DemoPack_1.dsk').read_bytes()
    tracks=[]
    for i in range(160):
        a=256+i*5376
        ids=d[a+26:a+106:8]
        assert sorted(ids)==list(range(1,11))
        for s in range(1,11):
            b=a+256+ids.index(s)*512
            tracks.append(d[b:b+512])
    yield 'ZX_DemoPack_1.dsk',b''.join(tracks)
    z=ZipFile(BytesIO(ZipFile('YM-Player.dsk.zip').read('YM-Player.dsk')))
    yield 'DTA_YM-Player01.mgt',z.read('DTA_YM-Player01.mgt')

def files(d):
    def sector(t,s):
        assert 0<=t%128<80 and 1<=s<=10
        i=((2*(t%128)+t//128)*10+s-1)*512
        return d[i:i+512]
    for i in range(80):
        a=sector(i//20,i//2%10+1)[i%2*256:][:256]
        if not a[0]&31:continue
        t,s=a[13:15]
        data=bytearray()
        for _ in range(int.from_bytes(a[11:13],'big')):
            b=sector(t,s)
            data.extend(b[:510])
            t,s=b[510:]
        assert (t,s)==(0,0)
        yield a[1:11].decode('latin1').strip(),bytes(data)

if __name__=='__main__':
    with open('catalog.csv','w',newline='',encoding='utf-8-sig') as f:
        w=csv.writer(f)
        w.writerow(['disk','name','sectors','first24_hex','sha256_with_header_padding'])
        for disk,d in disks():
            for i,(n,b) in enumerate(files(d)):
                w.writerow([disk,n,len(b)//510,b[:24].hex(),hashlib.sha256(b).hexdigest()])
                if n.startswith('ay-saa') or n.endswith('.YM') and i<8:print(n,len(b),b[:42])
            print(disk,i+1)
