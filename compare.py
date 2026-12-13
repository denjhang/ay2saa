"""A/B test ay2saa against the same input timeline. Python 3.10+ and NumPy."""
import argparse
import csv
import subprocess
import wave
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parent

def run(exe,*args):
    subprocess.run([str(exe),*args],check=True,stdout=subprocess.DEVNULL)

def pcm(path):
    with wave.open(str(path)) as f:
        assert (f.getframerate(),f.getsampwidth(),f.getnchannels())==(44100,2,2)
        return np.frombuffer(f.readframes(f.getnframes()),dtype='<i2').reshape(-1,2)

def features(x):
    # Stereo RMS at 20 ms, spectral energy in semitone bands at 100 ms.
    rms=[]
    spectra=[]
    win=np.hanning(4410)[:,None]
    hz=np.fft.rfftfreq(4410,1/44100)
    edges=np.unique(np.searchsorted(hz,30*2**(np.arange(110)/12)))
    edges=edges[edges<len(hz)]
    for i in range(0,len(x),4410*80):
        part=x[i:i+4410*80].astype(float)
        part=np.pad(part,((0,-len(part)%4410),(0,0)))
        rms.append(np.sqrt(np.mean(part.reshape(-1,882,2)**2,axis=1)))
        power=np.abs(np.fft.rfft(part.reshape(-1,4410,2)*win,axis=1))**2
        spectra.append(np.sqrt(np.add.reduceat(power.sum(axis=2),edges,axis=1)[:,:-1]))
    return np.vstack(rms),np.vstack(spectra)

def metrics(a,b):
    x,fx=a
    y,fy=b
    ax=np.linalg.norm(x,axis=1)
    ay=np.linalg.norm(y,axis=1)
    if not ax.max():raise ValueError('Silent AY reference')
    active=ax>ax.max()*.01
    def db(v):return 20*np.log10(np.maximum(v,1e-6))
    delta=db(ay[active])-db(ax[active])
    err=delta-np.median(delta)
    silent=not np.any(ay[active]>=1)
    def balance(r):
        return (r[:,1]-r[:,0])/np.maximum(1,r.sum(axis=1))
    norm=np.linalg.norm(fx,axis=1)
    sim=(fx*fy).sum(axis=1)/np.maximum(norm*np.linalg.norm(fy,axis=1),1e-9)
    def onset(r):return np.maximum(0,np.diff(r))
    da,dbb=onset(ax),onset(ay)
    return dict(spectrum=np.average(sim,weights=norm+1e-12),
                envelope_db=None if silent else np.mean(abs(err)),
                gain_db=None if silent else np.median(delta),
                balance_error=np.mean(abs(balance(x)[active]-balance(y)[active])),
                onset_cosine=da@dbb/max(1e-9,np.linalg.norm(da)*np.linalg.norm(dbb)),
                lost_ms=20*np.sum(ay[active]<1))

def compare(src,folder,baseline):
    folder.mkdir(exist_ok=True,parents=True)
    ref=folder/'ay.vgm'
    run(ROOT/'ay2saa.exe','--ay-reference',src,ref)
    run(ROOT/'render.exe',ref,folder/'ay.wav')
    x=pcm(folder/'ay.wav')
    original=features(x)
    for name,exe,args in [('baseline',baseline,[]),('current',ROOT/'ay2saa.exe',[]),
                          ('soft',ROOT/'ay2saa.exe',['--soft'])]:
        if not exe:continue
        vgm=folder/(name+'.vgm')
        wav=folder/(name+'.wav')
        run(exe,*args,ref,vgm)
        run(ROOT/'render.exe',vgm,wav)
        y=pcm(wav)
        if len(x)!=len(y):raise ValueError('duration changed')
        row=dict(input=src.name,variant=name,seconds=round(len(y)/44100,4),
                 size=vgm.stat().st_size,clipped=int((np.abs(y.astype(np.int32))>=32767).sum()))
        row.update({k:None if v is None else round(float(v),5) for k,v in metrics(original,features(y)).items()})
        print(row,flush=True)
        yield row

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('inputs',type=Path,nargs='+')
    parser.add_argument('--baseline',type=Path)
    parser.add_argument('--out',type=Path,default=ROOT/'dist'/'ab')
    opt=parser.parse_args()
    opt.out.mkdir(parents=True,exist_ok=True)
    with (opt.out/'metrics.csv').open('w',newline='') as f:
        writer=None
        for i,src in enumerate(opt.inputs):
            for row in compare(src,opt.out/f'{i:02}-{src.name}',opt.baseline and opt.baseline.resolve()):
                if writer is None:
                    writer=csv.DictWriter(f,fieldnames=list(row))
                    writer.writeheader()
                writer.writerow(row)
                f.flush()
