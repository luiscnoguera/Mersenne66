#!/usr/bin/env python3
"""Local regression tests; Python 3, no external dependencies."""
import os
import pathlib, subprocess, tempfile, time, signal
root=pathlib.Path(__file__).resolve().parent
exact=root/('mersenne66.exe' if os.name=='nt' else 'mersenne66')
fft=root/('mersenne66_fft.exe' if os.name=='nt' else 'mersenne66_fft')
with tempfile.TemporaryDirectory() as td:
    def run(*args, code=0):
        r=subprocess.run(list(map(str,args)),cwd=td,text=True,capture_output=True)
        assert r.returncode==code,(args,r.returncode,r.stdout,r.stderr)
        return r.stdout
    for p in (5,7,13,17,19,23,31,61,89,107,127,521,607,1279,2203,2281,3217):
        N=(1<<p)-1;x=4
        for _ in range(p-2):x=(x*x-2)%N
        output=run(exact,'search',p,'--factors',0)
        assert ('PRIME (exact LL' in output)==(x==0),output
        if x==0:
            assert 'PRIME PROVEN' in run(exact,'verify',f'M{p}.mpn.cert')
    assert '18900000127' in run(exact,'search',150000001)
    assert 'exponent is not prime' in run(exact,'search',21)
    for p in (63,64,65,127,128,129,3217,19937):
        assert 'match=NO' not in run(exact,'benchmark',p,100)
    original=pathlib.Path(td)/'M3217.mpn.cert'
    bad=pathlib.Path(td)/'bad.cert'; data=bytearray(original.read_bytes());data[60]^=1;bad.write_bytes(data)
    run(exact,'verify',bad,code=2)
    proc=subprocess.Popen([str(exact),'search','44497','--factors','0'],cwd=td,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    time.sleep(.15);proc.send_signal(signal.SIGINT);out,err=proc.communicate(timeout=15)
    assert proc.returncode==130,(out,err)
    out=run(exact,'search',44497,'--factors',0)
    assert 'Resuming' in out and 'PRIME (exact LL' in out,out
    assert 'PRIME PROVEN' in run(exact,'verify','M44497.mpn.cert')
    if fft.exists():
        for p in (127,3217,19937,756839):
            assert 'match=NO' not in run(fft,'benchmark',p,100,'--threads',2)
        assert 'PROVISIONAL PRIME' in run(fft,'search',3217,'--engine','fft','--factors',0)
        assert 'PRIME PROVEN' in run(exact,'verify','M3217.fft.cert')
print('OK: LL, certificates, controls, CRC, pause/resume and engine comparison.')
