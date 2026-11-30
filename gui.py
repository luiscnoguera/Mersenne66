#!/usr/bin/env python3
"""Mersenne66: local GUI; mathematical tests run in C."""
import os, pathlib, queue, signal, subprocess, threading, re, sys, tempfile
import tkinter as tk
from tkinter import ttk, messagebox, filedialog
ROOT=pathlib.Path(sys.executable if getattr(sys,"frozen",False) else __file__).resolve().parent
WORK=ROOT/'results'; WORK.mkdir(exist_ok=True)
MOTORS={}
for motor, choices in {
    'mpn':('mersenne66','mersenne66_all','mersenne66_gwnum','mersenne66_fft'),
    'gmp':('mersenne66','mersenne66_all','mersenne66_gwnum','mersenne66_fft'),
    'gwnum':('mersenne66_all','mersenne66_gwnum'),
    'fft':('mersenne66_all','mersenne66_fft')}.items():
    for name in choices:
        path=ROOT/(name+(".exe" if os.name=="nt" else ""))
        if path.is_file() and os.access(path,os.X_OK): MOTORS[motor]=path; break

class App:
    def __init__(self,root):
        self.root=root; self.proc=None; self.events=queue.Queue(); self.closing=False; self.outcome=None; self.mode=None; self.stop_dir=None; self.stop_path=None
        root.title('Mersenne66 1.4.1 | Discovery and verification'); root.geometry('900x690'); root.minsize(650,530)
        frame=ttk.Frame(root,padding=16); frame.pack(fill='both',expand=True)
        frame.columnconfigure(0,weight=1); frame.rowconfigure(7,weight=1)
        ttk.Label(frame,text='Mersenne66',font=('TkDefaultFont',23,'bold')).grid(row=0,column=0,sticky='w')
        ttk.Label(frame,text='Mersenne prime research  ·  100–35 model').grid(row=1,column=0,sticky='w',pady=(0,12))
        self.tabs=ttk.Notebook(frame); self.tabs.grid(row=2,column=0,sticky='ew')
        d=ttk.Frame(self.tabs,padding=12); v=ttk.Frame(self.tabs,padding=12)
        self.tabs.add(d,text='1. Discover a prime'); self.tabs.add(v,text='2. Verify certificate'); d.columnconfigure(1,weight=1); v.columnconfigure(1,weight=1)
        self.p=tk.StringVar(value=''); self.limit=tk.StringVar(); self.interval=tk.StringVar(); self.cert=tk.StringVar(); self.resume=tk.BooleanVar(value=True); self.vresume=tk.BooleanVar(value=False)
        self.motor=tk.StringVar(value='gwnum' if 'gwnum' in MOTORS else 'mpn'); self.vmotor=tk.StringVar(value='mpn'); self.threads=tk.StringVar(value=str(min(4,os.cpu_count() or 1))); self.status=tk.StringVar(value='Enter an exponent or select a certificate.'); self.stage=tk.StringVar(value='Idle'); self.live=tk.StringVar(value=''); self.saved=tk.StringVar(value='No certificate has been generated yet.')
        ttk.Label(d,text='Candidate exponent p').grid(row=0,column=0,sticky='w',padx=(0,12)); entry=ttk.Entry(d,textvariable=self.p,font=('TkDefaultFont',14)); entry.grid(row=0,column=1,columnspan=2,sticky='ew',pady=4); entry.bind('<Return>',lambda _:self.start('search')); entry.focus_set()
        ttk.Label(d,text='k limit (optional)').grid(row=1,column=0,sticky='w'); ttk.Entry(d,textvariable=self.limit).grid(row=1,column=1,columnspan=2,sticky='ew',pady=4)
        ttk.Label(d,textvariable=self.interval,wraplength=750).grid(row=2,column=0,columnspan=3,sticky='w',pady=(0,6))
        ttk.Label(d,text='Discovery engine').grid(row=3,column=0,sticky='w'); ttk.Combobox(d,textvariable=self.motor,values=list(MOTORS),state='readonly').grid(row=3,column=1,sticky='ew')
        ttk.Checkbutton(d,text='Resume local checkpoint if available',variable=self.resume).grid(row=4,column=0,columnspan=3,sticky='w',pady=4)
        db=ttk.Frame(d); db.grid(row=5,column=0,columnspan=3,sticky='ew',pady=(6,0))
        self.start_btn=ttk.Button(db,text='Test and create certificate',command=lambda:self.start('search')); self.start_btn.pack(side='left',padx=(0,8))
        self.factor_btn=ttk.Button(db,text='Precheck only',command=lambda:self.start('factor')); self.factor_btn.pack(side='left')
        self.bench_btn=ttk.Button(db,text='Benchmark speed',command=lambda:self.start('benchmark')); self.bench_btn.pack(side='left',padx=(8,0))
        ttk.Label(v,text='.cert file').grid(row=0,column=0,sticky='w',padx=(0,12)); ttk.Entry(v,textvariable=self.cert).grid(row=0,column=1,sticky='ew',pady=4); self.browse_btn=ttk.Button(v,text='Browse…',command=self.browse); self.browse_btn.grid(row=0,column=2,padx=(8,0))
        ttk.Label(v,text='Verification engine').grid(row=1,column=0,sticky='w'); ttk.Combobox(v,textvariable=self.vmotor,values=list(MOTORS),state='readonly').grid(row=1,column=1,sticky='ew',pady=4)
        ttk.Label(v,text='MPN/GMP: exact proof. FFT/gwnum: provisional result.\nThe certificate first passes through the exact Jacobi filter.',wraplength=750).grid(row=2,column=0,columnspan=3,sticky='w',pady=4)
        ttk.Checkbutton(v,text='Resume ONLY my own verification checkpoint',variable=self.vresume).grid(row=3,column=0,columnspan=3,sticky='w',pady=4)
        self.verify_btn=ttk.Button(v,text='Jacobi filter → confirm primality',command=self.verify); self.verify_btn.grid(row=4,column=0,columnspan=3,sticky='w',pady=(6,0))
        controls=ttk.Frame(frame); controls.grid(row=3,column=0,sticky='ew',pady=8)
        ttk.Label(controls,text='Threads (FFT / gwnum):').pack(side='left'); ttk.Spinbox(controls,from_=1,to=64,textvariable=self.threads,width=5).pack(side='left',padx=6)
        self.stop_btn=ttk.Button(controls,text='Pause / stop',command=self.stop,state='disabled'); self.stop_btn.pack(side='right')
        ttk.Label(frame,textvariable=self.stage,font=('TkDefaultFont',12,'bold')).grid(row=4,column=0,sticky='w')
        self.progress=ttk.Progressbar(frame,maximum=100,mode='determinate'); self.progress.grid(row=5,column=0,sticky='ew',pady=4)
        ttk.Label(frame,textvariable=self.status,wraplength=820).grid(row=6,column=0,sticky='w',pady=(0,6))
        logbox=ttk.Frame(frame); logbox.grid(row=7,column=0,sticky='nsew'); logbox.columnconfigure(0,weight=1); logbox.rowconfigure(0,weight=1)
        self.log=tk.Text(logbox,height=10,wrap='word',state='disabled',font=('TkFixedFont',10)); self.log.grid(row=0,column=0,sticky='nsew'); scroll=ttk.Scrollbar(logbox,command=self.log.yview); scroll.grid(row=0,column=1,sticky='ns'); self.log.configure(yscrollcommand=scroll.set)
        ttk.Label(frame,text=f'Search certificates and checkpoints: {WORK}',wraplength=820).grid(row=8,column=0,sticky='w',pady=(8,0))
        ttk.Label(frame,textvariable=self.live,wraplength=820).grid(row=9,column=0,sticky='w',pady=(4,0))
        ttk.Label(frame,textvariable=self.saved,wraplength=820).grid(row=10,column=0,sticky='w',pady=(4,0))
        ttk.Button(frame,text='Open results folder',command=self.open_results).grid(row=11,column=0,sticky='w',pady=(4,0))
        self.p.trace_add('write',self.update_interval); self.limit.trace_add('write',self.update_interval); self.update_interval(); root.protocol('WM_DELETE_WINDOW',self.close); root.after(80,self.poll)
    def open_results(self):
        try:
            if os.name=="nt": os.startfile(WORK)
            elif os.environ.get("WSL_DISTRO_NAME"): subprocess.Popen(["explorer.exe",subprocess.check_output(["wslpath","-w",str(WORK)],text=True).strip()])
            else: subprocess.Popen(["xdg-open",str(WORK)])
        except (OSError,subprocess.CalledProcessError) as e: messagebox.showerror("Folder",str(e))
    def update_interval(self,*_):
        try:
            p=int(self.p.get()); k=int(self.limit.get()) if self.limit.get().strip() else p//200
            if not 2<=p<=300000000 or not 0<=k<=1000000000: raise ValueError
            self.interval.set(f'k = 1…{k:,} | maximum q = {2*p*k+1:,}' if k else 'Empty range (k=0). Leave blank for 0.5% of p.')
        except ValueError: self.interval.set('Default range: k ≤ ⌊p/200⌋. Enter the exponent without separators.')
    def options(self,motor):
        threads=int(self.threads.get())
        if motor not in MOTORS: raise ValueError('Compile the engine first (make, make fft or make gwnum).')
        if not 1<=threads<=64: raise ValueError('Threads: 1 to 64.')
        return str(MOTORS[motor]),['--engine',motor,'--threads',str(threads)]
    def start(self,mode):
        if self.proc: return
        try:
            p=int(self.p.get()); k=self.limit.get().strip()
            if not 2<=p<=300000000 or (k and not 0<=int(k)<=1000000000): raise ValueError('Exponent: 2 to 300 million; k: 0 to 1 billion.')
            exe,opts=self.options(self.motor.get()); cmd=[exe,mode,str(p),*opts]+(['--factors',str(int(k))] if k else [])+(['--resume'] if self.resume.get() else ['--fresh'])
            if mode=='benchmark':
                if p<5: raise ValueError('Benchmark requires p >= 5.')
                cmd=[exe,'benchmark',str(p),str(8 if p>=10000000 else 100),*opts]
        except ValueError as e: messagebox.showerror('Invalid input',str(e)); return
        self.launch(cmd,mode)
    def browse(self):
        path=filedialog.askopenfilename(initialdir=WORK,filetypes=[('Mersenne66 certificates','*.cert'),('All files','*')])
        if path: self.cert.set(path); self.vresume.set(False)
    def verify(self):
        if self.proc: return
        try:
            path=pathlib.Path(self.cert.get()).expanduser().resolve()
            if not self.cert.get().strip() or not path.is_file(): raise ValueError('Select an existing .cert file.')
            exe,opts=self.options(self.vmotor.get())
        except (ValueError,OSError) as e: messagebox.showerror('Certificate / engine',str(e)); return
        self.launch([exe,'verify',str(path),*opts,'--resume' if self.vresume.get() else '--fresh'],'verify')
    def append(self,line):
        self.log.configure(state='normal'); self.log.insert('end',line+'\n'); self.log.see('end'); self.log.configure(state='disabled')
    def launch(self,cmd,mode):
        self.stop_dir=tempfile.TemporaryDirectory(prefix='m66-'); self.stop_path=pathlib.Path(self.stop_dir.name)/'stop'
        cmd=[*cmd,'--progress','--stop-file',str(self.stop_path)]
        try: self.proc=subprocess.Popen(cmd,cwd=WORK,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,encoding='utf-8',errors='replace',bufsize=1,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
        except OSError as e:
            self.stop_dir.cleanup(); self.stop_dir=None; messagebox.showerror('Error',str(e)); return
        self.mode=mode; self.outcome=None; self.live.set(''); self.saved.set('Certificate: pending' if mode=='search' else 'File: '+self.cert.get() if mode=='verify' else 'This mode does not generate a certificate'); self.stage.set('Starting'); self.status.set('Running…'); self.progress['value']=0; self.log.configure(state='normal'); self.log.delete('1.0','end'); self.log.configure(state='disabled')
        for b in (self.start_btn,self.factor_btn,self.bench_btn,self.verify_btn,self.browse_btn): b.configure(state='disabled')
        self.stop_btn.configure(state='normal'); proc=self.proc
        def reader():
            for line in proc.stdout: self.events.put(('line',line.strip()))
            self.events.put(('done',proc.wait()))
        threading.Thread(target=reader,daemon=True).start()
    def poll(self):
        try:
            while True:
                kind,val=self.events.get_nowait()
                if kind=='line':
                    if not val: continue
                    if val.startswith('PROGRESS: '):
                        self.live.set(val.removeprefix('PROGRESS: '))
                        match=re.search(r'\((\d+(?:\.\d+)?)%\)',val)
                        if match: self.progress['value']=float(match.group(1))
                        continue
                    self.append(val)
                    if val.startswith('STAGE '):
                        self.stage.set(val.replace('STAGE ','',1)); self.status.set('Running…')
                        if val.startswith(('STAGE PRECHECK','STAGE READING','STAGE CONSTRUCTION')): self.progress['value']=0
                        elif val.startswith('STAGE CONFIRMATION') and self.mode=='verify': self.progress['value']=0
                        elif val.startswith('STAGE CERTIFICATE'): self.progress['value']=100
                    if val.startswith('Certificate: '):
                        path=str(WORK/val.split(': ',1)[1]); self.cert.set(path); self.saved.set('Certificate saved to: '+path); self.vresume.set(False)
                    if val.startswith(('Paused: saved ','Verification paused: ')): self.saved.set(val)
                    if val.startswith(('PRIME','COMPOSITE','ZERO FFT','NONZERO FFT','Certificate rejected','Certificate not confirmed','No new certificate created')) or 'exponent is not prime' in val or 'is prime by direct inspection' in val:
                        self.outcome=val; self.status.set(val)
                    elif val.startswith(('No factor','Empty range')) and self.mode=='factor': self.outcome=val; self.status.set(val)
                    elif val.startswith('Jacobi filter'): self.status.set(val)
                    elif val.startswith('Factoring:'): self.status.set(val)
                    elif val.startswith('ERROR:'): self.outcome=val; self.status.set(val)
                    match=re.search(r'\((\d+(?:\.\d+)?)%\)',val)
                    if match:
                        self.progress['value']=float(match.group(1)); self.status.set(val)
                else:
                    self.proc=None
                    if self.stop_dir: self.stop_dir.cleanup(); self.stop_dir=None
                    if self.mode=='search' and self.saved.get()=='Certificate: pending': self.saved.set('No new certificate was generated.')
                    if val==130: self.stage.set('Paused / stopped'); self.status.set('Resume from your local checkpoint if available.')
                    elif val==0: self.stage.set('Finished'); self.progress['value']=100; self.status.set(self.outcome or 'Process finished. See the log.')
                    else: self.stage.set('Rejected / error'); self.status.set(self.outcome or f'Code {val}. See the log.')
                    for b in (self.start_btn,self.factor_btn,self.bench_btn,self.verify_btn,self.browse_btn): b.configure(state='normal')
                    self.stop_btn.configure(state='disabled')
                    if self.closing: self.root.destroy(); return
        except queue.Empty: pass
        self.root.after(80,self.poll)
    def stop(self):
        if self.proc and self.proc.poll() is None:
            try: self.stop_path.touch(); self.status.set('Stopping safely at the end of the block…')
            except OSError as e: messagebox.showerror('Pause',str(e))
    def close(self):
        if self.proc:
            if messagebox.askyesno('Exit','Pause the calculation and close after saving?'): self.closing=True; self.stop()
        else: self.root.destroy()
if __name__=='__main__':
    root=tk.Tk(); App(root); root.mainloop()
