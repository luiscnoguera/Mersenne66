#!/usr/bin/env python3
"""End-to-end tests of the exact C discovery and verification engines."""
import os
import pathlib, subprocess, tempfile, struct, zlib, random, time
ROOT=pathlib.Path(__file__).resolve().parent
EXE=ROOT/('mersenne66.exe' if os.name=='nt' else 'mersenne66')
with tempfile.TemporaryDirectory() as td:
    d=pathlib.Path(td)
    def run(*args,code=0):
        r=subprocess.run([str(EXE),*map(str,args)],cwd=d,capture_output=True,text=True)
        assert r.returncode==code,(args,r.returncode,r.stdout,r.stderr)
        return r.stdout+r.stderr
    assert '18900000127' in run('search',150000001) and not list(d.iterdir())
    print('OK: real factor found; no certificate or checkpoint created.')
    for p in (5,7,13,17,19,31,127,3217,44497):
        s=run('search',p,'--fresh')
        assert s.index('STAGE PRECHECK')<s.index('STAGE CONSTRUCTION')<s.index('STAGE JACOBI')<s.index('STAGE CONFIRMATION')<s.index('STAGE CERTIFICATE'),s
        assert 'PRIME (exact LL' in s and 'Jacobi filter k=' in s and ': OK (' in s,s
        path=d/f'M{p}.mpn.cert'; assert path.exists()
        data=path.read_bytes(); n=(p+7)//8; assert len(data)==56+2*n
        a=int.from_bytes(data[48:48+n],'little'); c=int.from_bytes(data[48+n:48+2*n],'little'); N=(1<<p)-1; m=p//3-1; b=p-2-m; k=min(5,b-1)
        if p<=3217:
            x=4
            for i in range(b):
                if i==b-k: assert x==a
                x=(x*x-2)%N
            assert x==c
            for _ in range(m): x=(x*x-2)%N
            assert x==0
        else:
            x=a
            for _ in range(k): x=(x*x-2)%N
            assert x==c
        v=run('verify',path)
        assert v.index('STAGE READING')<v.index('STAGE JACOBI')<v.index('STAGE CONFIRMATION')<v.index('PRIME PROVEN'),v
        print(f'OK: M{p}, witnesses, filter and independent proof ({m} squares).')
    for p in (11,23,653):
        s=run('search',p,'--factors',0,'--fresh'); assert 'COMPOSITE (exact LL)' in s and not (d/f'M{p}.mpn.cert').exists(),s
    print('OK: 3 composites without prior factor; no certificates published.')
    p=127; path=d/f'M{p}.mpn.cert'; data=path.read_bytes(); n=(p+7)//8; N=(1<<p)-1; k=5
    def new_cert(name,a,c):
        body=data[:48]+a.to_bytes(n,'little')+c.to_bytes(n,'little'); path=d/name; path.write_bytes(body+struct.pack('<Q',zlib.crc32(body))); return path
    orig_a=int.from_bytes(data[48:48+n],'little'); orig_c=int.from_bytes(data[48+n:48+2*n],'little')
    bad=new_cert('modified.cert',orig_a,(orig_c+1)%N)
    s=run('verify',bad,code=1); assert 'REJECTED' in s and 'STAGE CONFIRMATION' not in s and not pathlib.Path(str(bad)+'.mpn.vckp').exists(),s
    print('OK: modified certificate with valid CRC rejected by Jacobi before final third.')
    rng=random.Random(35)
    while True:
        a=rng.randrange(3,N-2)
        if pow(a+2,(N-1)//2,N)==1 and pow(a-2,(N-1)//2,N)==N-1:
            c=a
            for _ in range(k): c=(c*c-2)%N
            x=c
            for _ in range(p//3-1): x=(x*x-2)%N
            if x and c not in (2,N-2): break
    fake=new_cert('fabricated.cert',a,c)
    s=run('verify',fake,code=1); assert ': OK (' in s and 'STAGE CONFIRMATION' in s and 'Certificate not confirmed' in s and 'PRIME PROVEN' not in s,s
    print('OK: consistent fabricated certificate passes Jacobi but fails exact confirmation.')
    bad_crc=d/'crc.cert'; bad_crc.write_bytes(data[:-1]+bytes([data[-1]^1])); s=run('verify',bad_crc,code=2); assert 'invalid CRC' in s and 'STAGE JACOBI' not in s
    print('OK: invalid CRC rejected before Jacobi.')
    s=run('verify',path); assert 'Resuming' not in s
    s=run('verify',path,'--resume'); assert 'Resuming verification' in s
    print('OK: fresh verification by default; explicit local resume.')
