"""Exercise pure envelope bass, oscillator pitch and stereo routing with libvgm VB."""
import tempfile
import struct
from pathlib import Path
import numpy as np
from compare import ROOT, run, pcm, metrics, features

def write_ym(path,frames):
    path.write_bytes(b'YM3!'+b''.join(map(bytes,zip(*frames))))

def bass(path):
    frames=[]
    for period in (32,55,80,100):
        for i in range(50):
            frames.append(struct.pack('<3H5BHB',0,0,0,0,63,16,0,0,period,8 if i==0 else 255))
    write_ym(path,frames)

def render(tmp,src,variant):
    vgm=tmp/(variant+'.vgm')
    wav=tmp/(variant+'.wav')
    args={'ref':['--ay-reference'],'auto':[],'soft':['--soft']}[variant]
    run(ROOT/'ay2saa.exe',*args,src,vgm)
    run(ROOT/'render.exe',vgm,wav)
    return pcm(wav).astype(float)

def peak(x):
    # Hann window with zero padding followed by quadratic peak interpolation.
    n=262144
    y=np.abs(np.fft.rfft(x*np.hanning(len(x)),n))
    i=np.argmax(y)
    assert 0<i<len(y)-1 and y[i]>1
    a,b,c=y[i-1:i+2]
    return (i+0.5*(a-c)/(a-2*b+c))*44100/n

def main(tmp):
    src=tmp/'bass.ym'
    bass(src)
    ref=render(tmp,src,'ref')
    for variant in ('auto','soft'):
        x=render(tmp,src,variant)
        assert len(ref)==len(x)==176400
        result=metrics(features(ref),features(x))
        assert result['lost_ms']==0 and result['spectrum']>.95
        errors=[]
        for a,b in zip(np.split(ref,4),np.split(x,4)):
            errors.append(1200*np.log2(peak(b[:,0])/peak(a[:,0])))
        print(variant,'bass pitch error (cents)',np.round(errors,2))
        assert max(map(abs,errors))<6
    src=tmp/'tones.ym'
    frames=[]
    for j in range(3):
        v=[0]*3
        v[j]=15
        frames.extend([struct.pack('<3H5BHB',284,284,284,0,56,*v,0,255)]*50)
    write_ym(src,frames)
    x=render(tmp,src,'auto')
    for j,block in enumerate(np.split(x,3)):
        l,r=block[4410:].std(axis=0)
        assert [l>3*r,abs(l-r)<1,r>3*l][j]
        assert abs(1200*np.log2(peak(block.sum(axis=1))/(2000000/16/284)))<4
    print('Envelope bass, pitch and stereo audio checks passed.')

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:
        main(Path(tmp))
