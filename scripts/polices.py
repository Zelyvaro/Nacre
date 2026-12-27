# -*- coding: utf-8 -*-
"""Prépare les polices de Nacre à partir de Manrope (licence OFL, res/Manrope-OFL.txt).
   python scripts/polices.py Manrope.ttf   ->  res/NacreUI.ttf (variable, pour l'interface) et res/NacreUI-*.ttf (fixes, pour Windows)
Les hauteurs de ligne et les largeurs de chiffres suivent celles de Segoe UI : les mises en page des apps ne bougent pas."""
import copy, io, os, sys
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer
from fontTools.ttLib.tables._f_v_a_r import NamedInstance
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = TTFont(sys.argv[1])
def noms(f, fam, sous, ps, typo=None, typos=None):
    n = f['name']; garde = {i: n.getDebugName(i) for i in (0, 13, 14)}; n.names = []
    v = {0: garde[0], 1: fam, 2: sous, 3: ps + ' Nacre', 4: fam + ('' if sous == 'Regular' else ' ' + sous), 5: 'Version 1.000', 6: ps, 13: garde[13], 14: garde[14], 16: typo, 17: typos}
    for i, t in v.items():
        if t: n.setName(t, i, 3, 1, 0x409)
def mesures(f):
    u = f['head'].unitsPerEm; h, o = f['hhea'], f['OS/2']; a, d = round(2210 / 2048 * u), round(514 / 2048 * u)
    h.ascent, h.descent, h.lineGap = a, -d, 0; o.sTypoAscender, o.sTypoDescender, o.sTypoLineGap = a, -d, 0; o.usWinAscent, o.usWinDescent = a, d; o.fsSelection |= 128
def chiffres(f):       # chiffres de même largeur, comme dans Segoe UI : une heure ne bouge pas en défilant
    c = f.getBestCmap(); g = {}
    for r in f['GSUB'].table.FeatureList.FeatureRecord:
        if r.FeatureTag == 'tnum':
            for i in r.Feature.LookupListIndex:
                for s in f['GSUB'].table.LookupList.Lookup[i].SubTable: g.update(getattr(getattr(s, 'ExtSubTable', s), 'mapping', {}))
    for t in f['cmap'].tables:
        for k in range(0x30, 0x3a):
            if t.isUnicode() and k in t.cmap and t.cmap[k] in g: t.cmap[k] = g[t.cmap[k]]
    return len(g)
def blancs(f):         # espaces et signes invisibles que les apps écrivent sans le savoir, dont l'espace fine du français
    from fontTools.ttLib.tables._g_l_y_f import Glyph
    [f[t].tableTag for t in ('gvar', 'glyf', 'hmtx', 'GDEF')]; c = f.getBestCmap(); u = f['head'].unitsPerEm; ordre = f.getGlyphOrder(); neuf = {}
    def vide(nom, large):
        ordre.append(nom); f['glyf'].glyphs[nom] = Glyph(); f['hmtx'].metrics[nom] = (large, 0); f['gvar'].variations[nom] = []; return nom
    fines = {0x2000: 2, 0x2001: 1, 0x2002: 2, 0x2003: 1, 0x2004: 3, 0x2005: 4, 0x2006: 6, 0x2008: 5, 0x2009: 5, 0x200A: 12, 0x202F: 5, 0x205F: 4.5}
    for k, d in fines.items():
        if k not in c: neuf[k] = vide('blanc%04X' % k, round(u / d))
    nul = vide('invisible', 0)
    for k in (0x200B, 0x200C, 0x200D, 0x200E, 0x200F, 0x202A, 0x202B, 0x202C, 0x202D, 0x202E, 0x2060, 0x2066, 0x2067, 0x2068, 0x2069, 0xFEFF):
        if k not in c: neuf[k] = nul
    for k, m in {0x2007: 0x30, 0x2010: 0x2D, 0x2011: 0x2D, 0x2012: 0x2013, 0x2015: 0x2014, 0x2219: 0xB7, 0x2126: 0x3A9, 0x2206: 0x394, 0x2236: 0x3A}.items():
        if k not in c and m in c: neuf[k] = c[m] if k != 0x2007 else vide('blanc2007', f['hmtx'][c[0x30]][0])
    f.setGlyphOrder(ordre); f['maxp'].numGlyphs = len(ordre)
    if 'HVAR' in f: del f['HVAR']
    for t in f['cmap'].tables:
        if t.isUnicode(): t.cmap.update(neuf)
    b = io.BytesIO(); f.save(b); return TTFont(io.BytesIO(b.getvalue()))
print('chiffres fixes :', chiffres(SRC), sorted({SRC['hmtx'][SRC.getBestCmap()[k]][0] for k in range(0x30, 0x3a)}))
SRC = blancs(SRC)
v = instancer.instantiateVariableFont(copy.deepcopy(SRC), {'wght': (300, 400, 800)}); mesures(v); noms(v, 'Nacre UI', 'Regular', 'NacreUI-Regular')
from fontTools.varLib.hvar import add_HVAR; add_HVAR(v)      # sans cette table, Windows garde les largeurs de la graisse normale et serre le gras
instancer.setMacOverlapFlags(v['glyf'])      # sans ce drapeau, Windows troue les lettres faites de plusieurs traits (m, n, u)
v['fvar'].instances = []
for p in range(300, 801, 50):       # Windows ne sait prendre que les graisses annoncées
    i = NamedInstance(); i.coordinates = {'wght': p}; i.subfamilyNameID = v['name'].addMultilingualName({'en': f'W{p}'}, minNameID=256); i.postscriptNameID = 0xFFFF; v['fvar'].instances.append(i)
v['fvar'].axes[0].axisNameID = v['name'].addMultilingualName({'en': 'Weight'}, minNameID=256)
if 'STAT' in v: del v['STAT']
v['OS/2'].usWeightClass = 400; v.save('res/NacreUI.ttf')
from ttfautohint import ttfautohint
for p, nom in ((300, 'Light'), (350, 'Semilight'), (400, 'Regular'), (600, 'Semibold'), (700, 'Bold')):
    f = instancer.instantiateVariableFont(copy.deepcopy(SRC), {'wght': p}, overlap=instancer.OverlapMode.REMOVE); mesures(f); o, h = f['OS/2'], f['head']; o.usWeightClass = p; ribbi = nom in ('Regular', 'Bold')
    noms(f, 'Nacre UI' if ribbi else 'Nacre UI ' + nom, nom if ribbi else 'Regular', 'NacreUI-' + nom, None if ribbi else 'Nacre UI', None if ribbi else nom)
    o.fsSelection = 128 | (32 if nom == 'Bold' else 64); h.macStyle = 1 if nom == 'Bold' else 0
    for t in ('STAT', 'MVAR', 'HVAR', 'avar'):
        if t in f: del f[t]
    b = io.BytesIO(); f.save(b); d = ttfautohint(in_buffer=b.getvalue(), hinting_range_min=8, hinting_range_max=40, windows_compatibility=False, no_info=True); g = TTFont(io.BytesIO(d)); mesures(g); g['head'].flags |= 1 << 3
    g.save(f'res/NacreUI-{nom}.ttf')
# les quatre polices fixes, serrées ensemble (LZMS, décompressé par Windows lui-même) : res/polices.bin
import ctypes, struct
brut = b''
for nom in ('Light', 'Semilight', 'Regular', 'Semibold', 'Bold'):
    d = open(f'res/NacreUI-{nom}.ttf', 'rb').read(); brut += struct.pack('<I', len(d)) + d; os.remove(f'res/NacreUI-{nom}.ttf')
cab = ctypes.WinDLL('cabinet'); h = ctypes.c_void_p(); assert cab.CreateCompressor(5, None, ctypes.byref(h)); o = ctypes.create_string_buffer(len(brut)); n = ctypes.c_size_t()
assert cab.Compress(h, brut, ctypes.c_size_t(len(brut)), o, ctypes.c_size_t(len(o)), ctypes.byref(n)); open('res/polices.bin', 'wb').write(o.raw[:n.value])
for n in sorted(os.listdir('res')): print(n, os.path.getsize('res/' + n))
