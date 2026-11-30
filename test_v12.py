#!/usr/bin/env python3
import os
import pathlib, subprocess, tempfile
root=pathlib.Path(__file__).resolve().parent
exe=root/('mersenne66.exe' if os.name=='nt' else 'mersenne66')
with tempfile.TemporaryDirectory() as td:
    d=pathlib.Path(td)
    def run(*args):
        return subprocess.check_output([str(exe),*map(str,args)],cwd=d,text=True,stderr=subprocess.STDOUT)
    s=run('search',150000001)
    assert '750000' in s and '18900000127' in s and 'k = 63' in s and not list(d.iterdir()),s
    assert pow(2,150000001,18900000127)==1
    print(s,end='')
    s=run('factor',150000029)
    assert '750000' in s and 'No factor' in s and not list(d.iterdir()),s
    print(s,end='')
    s=run('search',11,'--factors',1)
    assert 'q = 23' in s and not list(d.iterdir()),s
    assert 'Empty range' in run('factor',11)
    s=run('search',127)
    assert 'Starting Lucas' in s and 'PRIME (exact LL' in s and (d/'M127.mpn.cert').is_file(),s
    assert 'PRIME PROVEN' in run('verify','M127.mpn.cert','--fresh')
    print('OK: automatic and manual limits, proper factor, no files when factoring, LL and certificate paths.')
