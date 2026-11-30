#!/usr/bin/env python3
"""Real tests: requires linked gwnum. No simulated replacement."""
import os
import pathlib, subprocess, tempfile, sys, time, signal
root=pathlib.Path(__file__).resolve().parent
exe=root/('mersenne66_gwnum.exe' if os.name=='nt' else 'mersenne66_gwnum'); exact=root/('mersenne66.exe' if os.name=='nt' else 'mersenne66')
if not exe.is_file() or not exact.is_file():
    sys.exit('First run make and make gwnum GWROOT=...')
with tempfile.TemporaryDirectory() as td:
    def run(*args,code=0):
        r=subprocess.run([str(a) for a in args],cwd=td,text=True,capture_output=True)
        assert r.returncode==code,(args,r.returncode,r.stdout,r.stderr)
        return r.stdout
    for p in (127,3217,19937,44497,110503):
        for n in (1,17,100):
            out=run(exe,'benchmark',p,n,'--threads',2)
            assert 'gwnum:' in out and 'match=NO' not in out,out
    for p in (127,521,3217,44497):
        out=run(exe,'search',p,'--engine','gwnum','--threads',2,'--factors',0)
        assert 'PROVISIONAL PRIME' in out,out
        cert=f'M{p}.gwnum.cert'
        assert 'PRIME PROVEN' in run(exact,'verify',cert,'--fresh')
        assert 'provisional confirmation' in run(exe,'verify',cert,'--engine','gwnum','--threads',2,'--fresh')
    assert 'NONZERO' in run(exe,'search',653,'--engine','gwnum','--factors',0)
    # Interrupt a large test after initialization and resume. Ensure the result
    # comes from the same checkpoint, then confirm with exact arithmetic.
    p=86243
    proc=subprocess.Popen([str(exe),'search',str(p),'--engine','gwnum','--threads','1','--factors','0'],cwd=td,text=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    time.sleep(.15)
    if proc.poll() is None: proc.send_signal(signal.SIGINT)
    out,err=proc.communicate(timeout=60)
    assert proc.returncode in (0,130),(out,err)
    if proc.returncode==130:
        out=run(exe,'search',p,'--engine','gwnum','--threads',1,'--factors',0)
        assert 'Resuming' in out,out
    assert 'PROVISIONAL PRIME' in out,out
    assert 'PRIME PROVEN' in run(exact,'verify',f'M{p}.gwnum.cert','--fresh')
print('OK: real gwnum vs GMP, primes, composite, certificates and recovery.')
