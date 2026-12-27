// Ce qu'on lâche sur la barre devient une épingle : l'app du menu Démarrer si on la retrouve, sinon le fichier lui-même.
#include "pochettes.h"
#include "applis.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <propkey.h>

struct Visee { wstring id, cible, args, nom; };          // ce que dit un raccourci
static wstring ExtBas(const wstring& f) { wstring n = NomDe(f); size_t p = n.rfind(L'.'); return p == wstring::npos ? L"" : Bas(n.substr(p + 1)); }
static wstring SansExt(const wstring& f) { wstring n = NomDe(f), e = ExtBas(f); if (e == L"lnk" || e == L"url" || e == L"exe" || e == L"bat" || e == L"cmd") n.resize(n.size() - 4); return n; }
static Visee Lire_(const wstring& f) {
    Visee v; v.nom = SansExt(f); ComPtr<IShellLinkW> l; ComPtr<IPersistFile> p; ComPtr<IPropertyStore> s; wchar_t b[2048] = L"";
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) || FAILED(l.As(&p)) || FAILED(p->Load(f.c_str(), STGM_READ))) return v;
    if (SUCCEEDED(l.As(&s))) { PROPVARIANT x; PropVariantInit(&x); if (SUCCEEDED(s->GetValue(PKEY_AppUserModel_ID, &x)) && x.vt == VT_LPWSTR && x.pwszVal) v.id = x.pwszVal; PropVariantClear(&x); }
    if (l->GetPath(b, 2048, nullptr, 0) == S_OK) v.cible = Bas(b); b[0] = 0; if (SUCCEEDED(l->GetArguments(b, 2048))) v.args = b; return v;
}
// Une adresse de jeu, sans ses options : « com.epicgames.launcher://apps/… », « steam://rungameid/… »
static wstring Adresse(wstring a) { wchar_t b[2048] = L""; DWORD n = 2048; if (a.size() < 2000 && SUCCEEDED(UrlUnescapeW(a.data(), b, &n, 0))) a = b; return Bas(a.substr(0, a.find(L'?'))); }

// Une épingle « fichier: » se présente comme une app : même nom, même icône, mêmes menus.
const App* AppFichier(const wstring& id) {
    static std::unordered_map<wstring, App> vus; auto i = vus.find(Bas(id)); if (i != vus.end()) return &i->second; wstring f = id.substr(8), e = ExtBas(f); App a; a.id = id; a.nom = SansExt(f); a.cherche = SansAccent(a.nom);
    if (e == L"exe") a.exe = Bas(f); else if (e == L"lnk") { auto v = Lire_(f); if (v.args.empty() && ExtBas(v.cible) == L"exe") a.exe = v.cible; } return &(vus[Bas(id)] = a);
}
// Le programme d'une fenêtre est-il celui d'un fichier épinglé ?
wstring EpingleDuProgramme(const wstring& exe) {
    if (exe.empty()) return L""; auto voir = [&](const wstring& c) { return c.rfind(L"fichier:", 0) == 0 && AppFichier(c)->exe == exe; };
    for (auto& e : R.epingles) if (voir(e)) return e; for (auto& p : g_poch) if (p.lieu == L'm') for (auto& c : p.cles) if (voir(c)) return c; return L"";
}
wstring EpingleDe(const wstring& f) {
    if (f.empty() || f[0] == L':' || !Existe(f)) return L""; wstring e = ExtBas(f), nom = SansAccent(SansExt(f));
    if (e == L"lnk") {
        if (wstring i = AppDuRaccourci(f); !i.empty()) if (auto a = AppParId(i)) return a->id; auto v = Lire_(f); if (!v.id.empty()) if (auto a = AppParId(v.id)) return a->id;
        const App* un = nullptr; for (auto& a : g_apps) { bool meme = !v.cible.empty() && a.exe == v.cible; if (a.cherche == nom && (meme || !v.args.empty() || a.exe.empty() || v.cible.empty())) return a.id; if (meme && v.args.empty() && !un) un = &a; } if (un) return un->id;
    } else if (e == L"url") {
        wchar_t b[2048] = L""; GetPrivateProfileStringW(L"InternetShortcut", L"URL", L"", b, 2048, f.c_str()); wstring u = Adresse(b); if (!u.empty()) for (auto& a : g_apps) if (a.id.find(L"://") != wstring::npos && Adresse(a.id) == u) return a.id;
    } else if (e == L"exe") { wstring x = Bas(f); for (auto& a : g_apps) if (a.exe == x) return a.id; }
    // Un raccourci sans app connue : Nacre en garde une copie, pour que l'épingle survive à celui du bureau
    wstring g = f, d = Donnees() + L"\\epingles"; if ((e == L"lnk" || e == L"url") && Bas(f).rfind(Bas(d) + L"\\", 0)) { wstring s = d + Format(L"\\%08x", (unsigned)Empreinte(Bas(f))); CreateDirectoryW(d.c_str(), nullptr); CreateDirectoryW(s.c_str(), nullptr); if (CopyFileW(f.c_str(), (s + L"\\" + NomDe(f)).c_str(), FALSE)) g = s + L"\\" + NomDe(f); }
    return L"fichier:" + g;
}
