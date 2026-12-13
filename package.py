"""Build the release archive from a committed source tree and a local Windows build."""
import hashlib, subprocess, zipfile, pathlib, tempfile
P=pathlib.Path
dest=P('dist')
dest.mkdir(exist_ok=True)
archive=dest/'ay2saa-v1.1.0-rc1-windows-x64.zip'
subprocess.run(['git','archive','--format=zip','-o',archive,'HEAD'],check=True)
with zipfile.ZipFile(archive,'a',compression=zipfile.ZIP_DEFLATED) as z:
    z.write('ay2saa.exe')
with tempfile.TemporaryDirectory() as tmp:
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        z.extractall(tmp)
    subprocess.run([str(P(tmp)/'ay2saa.exe'),'example.ym','check.vgm'],cwd=tmp,check=True)
    assert (P(tmp)/'example.vgm').read_bytes()==(P(tmp)/'check.vgm').read_bytes()
    subprocess.run(['python','test_ay2saa.py'],cwd=tmp,check=True)
digest=hashlib.sha256(archive.read_bytes()).hexdigest()
archive.with_suffix('.sha256').write_text(digest+'  '+archive.name+'\n',encoding='ascii')
print(archive,digest)
