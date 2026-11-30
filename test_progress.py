#!/usr/bin/env python3
"""Progress and path test with redirected output; no external dependencies."""
import os, pathlib, subprocess, tempfile, time
ROOT=pathlib.Path(__file__).resolve().parent
EXE=ROOT/('mersenne66.exe' if os.name=='nt' else 'mersenne66')
with tempfile.TemporaryDirectory(prefix='M66 test ') as tmp:
    root=pathlib.Path(tmp)
    def run(*args,code=0):
        r=subprocess.run([str(EXE),*map(str,args)],cwd=root,text=True,capture_output=True)
        assert r.returncode==code,(args,r.returncode,r.stdout,r.stderr)
        return r.stdout
    s=run('search',44497,'--fresh','--progress'); lines=[l for l in s.splitlines() if l.startswith('PROGRESS: ')]
    assert lines and '100.00%' in lines[-1] and 'iter/s' in lines[-1] and 'remaining 0' in lines[-1] and 'ETA' in lines[-1],s
    path=root/'M44497.mpn.cert'; assert path.is_file() and str(path).replace('\\','/') in s.replace('\\','/'),s
    s=run('verify',path,'--progress'); assert 'PRIME PROVEN' in s and 'PROGRESS: Verification' in s
    s=run('verify',path); assert 'PROGRESS:' not in s and '\r' not in s
    s=run('search',5,'--fresh'); assert 'PRIME' in s
    s=run('verify',root/'M5.mpn.cert'); assert '0/0 (100.00%)' in s,s
    stop=root/'stop'; proc=subprocess.Popen([str(EXE),'search','86243','--fresh','--progress','--stop-file',str(stop)],cwd=root,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    time.sleep(.15); stop.touch(); out,err=proc.communicate(timeout=30)
    assert proc.returncode==130 and 'Paused: saved' in out,(out,err,proc.returncode)
    stop.unlink(); s=run('search',86243,'--resume'); assert 'Resuming' in s and 'PRIME' in s
    print('OK: progress, ETA, absolute path, M5 case, cooperative pause and resume.')
