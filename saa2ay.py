"""Convert consecutive 32-byte SAA1099 register snapshots to YM6."""
from pathlib import Path
import math, struct, sys

AY = 1773400
SAA = 8000000

def period(f, o):
    return min(4095,max(1,round(AY*32*(511-f)/(SAA<<o))))

def convert(data):
    if not data or len(data)%32:
        raise ValueError('Expected whole 32-byte frames')
    slots=[None]*3
    for pos in range(0,len(data),32):
        r=data[pos:pos+32]
        y=bytearray(16)
        y[7],y[13]=63,255
        active={}
        for c in range(6):
            amp=((r[c]&15)+(r[c]>>4))/30
            if r[28]&3==1 and amp and (r[20]|r[21])>>c&1:
                active[c]=amp
        keep=sorted(active,key=lambda c:active[c]*(1.12 if c in slots else 1),reverse=True)[:3]
        slots=[c if c in keep else None for c in slots]
        for c in keep:
            if c not in slots:
                slots[slots.index(None)]=c
        noise=None
        for c in keep:
            j=slots.index(c)
            o=r[16+c//2]>>(4*(c%2))&7
            p=period(r[8+c],o)
            struct.pack_into('<H',y,2*j,p)
            y[8+j]=max(1,round(15+2*math.log2(active[c])))
            if r[20]>>c&1:
                y[7]&=~(1<<j)
            if r[21]>>c&1:
                y[7]&=~(8<<j)
                if noise is None:
                    g=c//3
                    mode=r[22]>>(4*g)&3
                    k=g*3
                    noise=period(r[8+k],r[16+k//2]>>(4*(k%2))&7)/2 if mode==3 else AY*16*(1<<mode)/SAA
                    y[6]=min(31,max(1,round(noise)))
        yield bytes(y)

def save(data,path):
    frames=list(convert(data))
    header=struct.pack('>4s8sIIHIHIH',b'YM6!',b'LeOnArD!',len(frames),1,0,AY,50,0,0)
    Path(path).write_bytes(header+b'SAA conversion\x00Unknown\x0050 Hz\x00'+b''.join(map(bytes,zip(*frames)))+b'End!')

if __name__=='__main__':
    save(Path(sys.argv[1]).read_bytes(),sys.argv[2])
