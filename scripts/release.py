# -*- coding: utf-8 -*-
"""Publie une nouvelle version de Nacre.
Usage : python scripts/release.py 0.1.1
Il faut d'abord écrire release-notes/v0.1.1.md. Le script change la version, crée le commit et le tag, puis les envoie :
GitHub compile, essaie Nacre en vrai et publie la release si tout passe."""
import os, re, subprocess, sys

os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
if len(sys.argv) != 2 or not re.fullmatch(r'\d+\.\d+\.\d+', sys.argv[1]):
    sys.exit('Usage : python scripts/release.py X.Y.Z')
v = sys.argv[1]
if not os.path.exists(f'release-notes/v{v}.md'):
    sys.exit(f"Écris d'abord release-notes/v{v}.md")
open('src/version.h', 'w', encoding='utf-8', newline='\n').write(f'#pragma once\n#define NACRE_VERSION L"{v}"\n#define NACRE_VERSION_RC {v.replace(".", ",")},0\n')

def git(*a):
    print('> git', ' '.join(a[:3]))
    subprocess.run(['git', '-c', 'user.name=Zelyvaro', '-c', 'user.email=205991371+Zelyvaro@users.noreply.github.com', *a], check=True)

git('add', '-A')
if subprocess.run(['git', 'diff', '--cached', '--quiet']).returncode:
    git('commit', '-m', f'Nacre v{v}\n\nCo-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>')
git('tag', f'v{v}')
git('push', '-u', 'origin', 'main')
git('push', 'origin', f'v{v}')
print(f'v{v} envoyée : https://github.com/Zelyvaro/Nacre/actions')
