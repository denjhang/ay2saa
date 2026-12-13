"""Generate a short original stereo test pattern, 2 MHz YM3 at 50 Hz."""
from pathlib import Path
from struct import pack

frames=[]
for bar,root in enumerate([48,53,57,55,48,53,55,48]):
    for t in range(50):
        triad=[root,root+(3 if root==57 else 4),root+7]
        notes=[triad[(t//10+bar)%3]+12,root-12,triad[2]+12]
        periods=[round(2000000/16/(440*2**((note-69)/12))) for note in notes]
        mix=0x18 if t%25<3 else 0x38
        frames.append(pack('<3H5B',*periods,20,mix,15-t%10//2,13,16)
                      +pack('<HB',700,8 if t==0 else 255))
Path('example.ym').write_bytes(b'YM3!'+b''.join(map(bytes,zip(*frames))))

