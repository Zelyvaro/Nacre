# -*- coding: utf-8 -*-
"""Compilation rapide pour les essais : seuls les fichiers changés, sans optimisation globale. Sortie : obj/dev/Nacre.exe"""
import glob, os, subprocess, sys
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
os.makedirs('obj/dev', exist_ok=True)
VS = subprocess.run([os.path.join(os.environ['ProgramFiles(x86)'], r'Microsoft Visual Studio\Installer\vswhere.exe'), '-latest', '-products', '*', '-property', 'installationPath'], capture_output=True, text=True).stdout.strip()
ENV = 'obj/dev/env.txt'
if not os.path.exists(ENV):
    open('obj/dev/env.cmd', 'w').write(f'@call "{VS}\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul\n@set')
    open(ENV, 'w', encoding='utf-8').write(subprocess.run(['cmd', '/c', r'obj\dev\env.cmd'], capture_output=True, text=True, encoding='cp850').stdout)
env = dict(l.split('=', 1) for l in open(ENV, encoding='utf-8').read().splitlines() if '=' in l[1:])
from shutil import which
cl = which('cl', path=env.get('Path') or env.get('PATH'))
t = lambda p: os.path.getmtime(p) if os.path.exists(p) else 0
entetes = max(t(h) for h in glob.glob('src/*.h'))
faire = [c for c in glob.glob('src/*.cpp') if t('obj/dev/' + os.path.basename(c)[:-4] + '.obj') < max(t(c), 0 if 'media' in c else entetes)]
if faire:
    r = subprocess.run([cl, '/nologo', '/c', '/MP', '/std:c++20', '/utf-8', '/EHsc', '/O1', '/MT', '/W3', '/DUNICODE', '/D_UNICODE', '/DNOMINMAX', '/D_CRT_SECURE_NO_WARNINGS', '/Foobj\\dev\\'] + faire, env=env, capture_output=True)
    print('\n'.join(l for l in r.stdout.decode('cp850', 'replace').splitlines() if ': ' in l))
    if r.returncode: sys.exit(1)
subprocess.run([which('rc', path=env.get('Path') or env.get('PATH')), '/nologo', '/fo', 'obj/dev/nacre.res', 'res/nacre.rc'], env=env, check=True)
libs = 'user32 gdi32 shell32 ole32 oleaut32 advapi32 d2d1 dwrite windowscodecs dwmapi shlwapi propsys iphlpapi winhttp bcrypt powrprof msimg32 normaliz runtimeobject uuid version setupapi winmm'.split()
r = subprocess.run([os.path.join(os.path.dirname(cl), 'link.exe'), '/nologo', '/SUBSYSTEM:WINDOWS', '/MANIFEST:NO', '/OUT:obj\\dev\\Nacre.exe', 'obj/dev/nacre.res'] + glob.glob('obj/dev/*.obj') + [l + '.lib' for l in libs], env=env, capture_output=True)
print(r.stdout.decode('cp850', 'replace') or 'ok'); sys.exit(r.returncode)
