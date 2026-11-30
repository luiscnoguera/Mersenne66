#!/usr/bin/env python3
"""GUI test using a local display or Xvfb."""
import tempfile, pathlib, time, tkinter as tk
import gui
with tempfile.TemporaryDirectory() as td:
    gui.WORK=pathlib.Path(td)
    root=tk.Tk(); root.withdraw(); app=gui.App(root)
    def wait():
        end=time.monotonic()+20
        while app.proc is not None and time.monotonic()<end:
            root.update(); time.sleep(.02)
        assert app.proc is None, 'timed out'
        root.update()
    app.p.set('150000001'); app.start('search'); wait(); assert '18900000127' in app.status.get(),app.status.get()
    app.p.set('127'); app.start('search'); wait(); assert app.status.get().startswith('PRIME'),app.status.get(); assert pathlib.Path(app.cert.get()).is_file()
    app.tabs.select(1); app.verify(); wait(); assert app.status.get().startswith('PRIME PROVEN'),app.status.get()
    root.destroy()
print('OK: GUI: factor, discovery, automatic file selection and verification.')
