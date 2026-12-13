"""Register checks for the Windows ay2saa executable and supplied SAM disks."""
from inventory import disks,files,Path
from tempfile import TemporaryDirectory
from subprocess import run,DEVNULL
from itertools import permutations

def frame(v,mix=0x38,shape=255):
    return bytes([210,0,160,0,120,0,25,mix,*v,50,0,shape])

def play(frames,*options):
    with TemporaryDirectory() as tmp:
        src=Path(tmp)/'test.ym'
        out=src.with_suffix('.vgm')
        src.write_bytes(b'YM3!'+b''.join(map(bytes,zip(*frames))))
        run([str(Path('ay2saa.exe').resolve()),*options,src,out],check=True,stdout=DEVNULL)
        data=out.read_bytes()
    state=bytearray(32)
    states=[]
    i=256
    while data[i]!=102:
        cmd=data[i]
        i+=1
        if cmd==189:
            state[data[i]]=data[i+1]
            i+=2
        else:
            states.append(bytes(state))
            if cmd==97:i+=2
    return states

side=bytes([0,1,1,1,1,1,2,2,2,3,4,5,6,8,10,12])
tables=side+bytes(x*16 for x in side)+bytes.fromhex('00010101011111111122223344557788')
if Path('ZX_DemoPack_1.dsk').exists() and Path('YM-Player.dsk.zip').exists() and len(list(Path('.').glob('*.mgt')))==2:
    images=[dict(files(d)) for _,d in disks()]
    assert images[1]['pt3player'][9:]==images[2]['pt3player'][9:]
    assert tables==images[2]['ay-saa2'][9+0x25f0:9+0x2620]
    assert images[1]['pt3player'][9+0x32c0:9+0x32f0]==tables
    ym=images[3]['ayym    .O'][9:]
    assert ym[0xfca:0xfd0]==bytes.fromhex('21001901ff01')
    assert ym[0x160e:0x1610]==bytes.fromhex('cc10')
    print('Disk tables verified.')
for layout in map(''.join,permutations('ABC')):
    voices=[frame([15 if i==j else 0 for i in range(3)]) for j in range(3)]
    for j,s in enumerate(play(voices,'--stereo',layout)):
        a=s[(2,5,3)[j]]
        assert a==[0x3c,0x99,0xc3][layout.index('ABC'[j])]
for i,s in enumerate(play([frame([v]*3) for v in range(16)],'--stereo','sam')):
    assert (s[2],s[5],s[3])==(tables[16+i],tables[32+i],tables[i])
s=play([frame([15]*3,0)])[0]
assert s[20]==0x2c and s[21]==0x26 and s[22]==0x23 and s[1]==s[3]
seq=[frame([16,16,0],shape=8),frame([16,16,15]),frame([16,16,0])]
states=play(seq)
assert states[0][24:26]==bytes([134,134])
assert states[1][24:26]==bytes([134,0]) and states[-1][25]==0
assert all(not any(s[24:26]) for s in play(seq,'--soft'))
assert all(not any(s[24:26]) for s in play([frame([16,0,0],shape=10)]))
# Non-adjacent envelope voices use both groups when B is silent.
s=play([frame([16,0,16],shape=8)])[0]
assert s[24:26]==bytes([134,134]) and s[2]==0x3c and s[5]==0xc3
# With both gates disabled an envelope must still drive the DAC.
for shape in range(16):
    seq=[frame([16,0,0],mix=63,shape=shape)]+[frame([16,0,0],mix=63)]*2
    states=play(seq)
    assert any(s[2] for s in states) and all(s[20]==s[21]==0 for s in states)
print('Stereo permutations, noise and envelope checks passed.')
