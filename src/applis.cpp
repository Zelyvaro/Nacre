// Apps du Store. Leurs fenêtres sont hébergées par l'« Immersive Shell », que Windows réserve à explorer.exe.
// À la première app qui en a besoin, un processus à part (--applis) fait donc tourner l'explorateur en coulisse : barre
// cachée, bureau sous celui de Nacre. Il le referme une minute après la dernière de ces apps. Les apps de bureau
// empaquetées (Spotify, Bloc-notes…) s'en passent : elles se lancent par leur alias.
#include "applis.h"
#include "interface.h"
#include "pose.h"
#include <shobjidl.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <appmodel.h>

static const CLSID IMMERSIF = { 0xc2f03a33, 0x21f5, 0x47fa, { 0xb4, 0xbb, 0x15, 0x63, 0x62, 0xa2, 0xf2, 0x39 } };
static const wchar_t *PRET = L"Nacre.Applis.Pret", *UN = L"Nacre.Applis", *CLASSE = L"Nacre.Coquille"; enum { CEDER = WM_APP + 1, FINIR = WM_APP + 2, REPRENDRE = WM_APP + 3, PLACE = WM_APP + 4 };

// ── La fenêtre du bureau ──
static HWND g_coq = nullptr;
static bool Prendre(const wchar_t* titre) {
    auto f = (BOOL(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetShellWindow"); if (!f) return false; if (!g_coq) g_coq = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, CLASSE, titre, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (f(g_coq)) return true; DestroyWindow(g_coq); g_coq = nullptr; return false;
}
static HWND g_poste = nullptr;                           // reçoit les demandes, ne bouge pas
static LRESULT CALLBACK ProcPoste(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == CEDER) {                                    // le service démarre : la place est à lui jusqu'à sa fin
        if (g_coq) { DestroyWindow(g_coq); g_coq = nullptr; } PlateauCeder(); ClavierCeder();
        if (HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)w)) std::thread([p, h] { WaitForSingleObject(p, INFINITE); CloseHandle(p); PostMessageW(h, REPRENDRE, 0, 0); }).detach(); return 1;
    }
    if (m == REPRENDRE) { Journal(L"coulisse fermée, fenêtre du bureau %s", Prendre(L"interface") ? L"reprise" : L"perdue"); PlateauDevant(); BarresZone(); ClavierReprendre(); return 0; }
    if (m == PLACE) { PlateauDevant(); BarresZone(true); return 0; }      // l'explorateur a repris la zone de travail et les icônes
    if (m == FINIR) { PostQuitMessage(0); return 1; } return DefWindowProcW(h, m, w, l);
}
static void Classes(const wchar_t* poste) {
    WNDCLASSW c{}; c.lpfnWndProc = DefWindowProcW; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = CLASSE; RegisterClassW(&c); c.lpfnWndProc = ProcPoste; c.lpszClassName = poste; RegisterClassW(&c);
    g_poste = CreateWindowExW(0, poste, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
}
static HWND Poste(const wchar_t* c) { return FindWindowExW(HWND_MESSAGE, nullptr, c, nullptr); }
void CoquilleDebut() {
    Classes(L"Nacre.Poste"); if (HWND s = Poste(L"Nacre.Service")) { DWORD pid; GetWindowThreadProcessId(s, &pid); SendMessageW(g_poste, CEDER, pid, 0); Journal(L"fenêtre du bureau : au service des apps"); return; }   // interface relancée, le service a continué
    Journal(L"fenêtre du bureau : %s", Prendre(L"interface") ? L"en place" : L"refusée");
}

// ── L'explorateur en coulisse ──
static DWORD g_expl = 0; static bool g_bougee = false;
static void CacherBarre(HWND h) { wchar_t c[40] = L""; GetClassNameW(h, c, 40); if ((!wcscmp(c, L"Shell_TrayWnd") || !wcscmp(c, L"Shell_SecondaryTrayWnd")) && IsWindowVisible(h)) { SetWindowPos(h, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_HIDEWINDOW | SWP_ASYNCWINDOWPOS); g_bougee = true; } }
static void CALLBACK Montree(HWINEVENTHOOK, DWORD, HWND h, LONG o, LONG, DWORD, DWORD) { if (o == OBJID_WINDOW && h) CacherBarre(h); }
static void CacherBarres() { EnumWindows([](HWND h, LPARAM) -> BOOL { DWORD p; GetWindowThreadProcessId(h, &p); if (p == g_expl) CacherBarre(h); return TRUE; }, 0); }
static bool AppOuverte() { bool la = false; EnumWindows([](HWND h, LPARAM l) -> BOOL { wchar_t c[40] = L""; GetClassNameW(h, c, 40); if (!IsWindowVisible(h) || !GetWindowTextLengthW(h)) return TRUE; DWORD q = 0; GetWindowThreadProcessId(h, &q); if (!wcscmp(c, L"ApplicationFrameWindow") || Bas(NomDe(CheminDuProcessus(q))) == L"snippingtool.exe") { *(bool*)l = true; return FALSE; } return TRUE; }, (LPARAM)&la); return la; }
int HoteApplis() {
    HANDLE un = CreateMutexW(nullptr, TRUE, UN); if (GetLastError() == ERROR_ALREADY_EXISTS) return 0; (void)un; HANDLE pret = CreateEventW(nullptr, TRUE, FALSE, PRET); Classes(L"Nacre.Service"); ULONGLONG t0 = GetTickCount64();
    DWORD_PTR r; HWND inter = Poste(L"Nacre.Poste"); if (inter) SendMessageTimeoutW(inter, CEDER, GetCurrentProcessId(), 0, SMTO_ABORTIFHUNG, 4000, &r); for (int i = 0; i < 40 && GetShellWindow(); i++) Sleep(50); if (GetShellWindow()) { Journal(L"coulisse : la fenêtre du bureau reste prise"); return 1; }
    HANDLE p = ExplorateurLancer([&](DWORD pid) {
        g_expl = pid; SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_SHOW, nullptr, Montree, pid, 0, WINEVENT_OUTOFCONTEXT);
        for (ULONGLONG f = GetTickCount64() + 20000; GetTickCount64() < f;) {
            MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); CacherBarres();
            ComPtr<IClassFactory> k; if (SUCCEEDED(CoGetClassObject(IMMERSIF, CLSCTX_LOCAL_SERVER, nullptr, IID_PPV_ARGS(&k)))) { SetEvent(pret); break; } Sleep(40);
        }
    });
    if (!p) { Journal(L"coulisse : explorer.exe refuse de démarrer"); return 1; } bool ok = WaitForSingleObject(pret, 0) == WAIT_OBJECT_0; Journal(L"coulisse : %s en %d ms", ok ? L"prête" : L"en échec", (int)(GetTickCount64() - t0));
    if (inter) PostMessageW(inter, PLACE, 0, 0); g_bougee = false; SetTimer(g_poste, 1, 1000, nullptr); ULONGLONG vue = GetTickCount64(); bool fin = !ok; int tours = 0;
    while (!fin) {
        if (MsgWaitForMultipleObjects(1, &p, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0) break; MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) fin = true; else if (m.message == WM_TIMER) { CacherBarres(); if (g_bougee || ++tours < 8) { g_bougee = false; if (HWND i = Poste(L"Nacre.Poste")) PostMessageW(i, PLACE, 0, 0); } if (AppOuverte()) vue = GetTickCount64(); else if (GetTickCount64() - vue > 60000) fin = true; } else DispatchMessageW(&m); }
    }
    ResetEvent(pret); ExplorateurQuitter(p, g_expl); CloseHandle(p); return !ok;
}
bool ApplisPretes(int ms) {
    if (g_essai) return false; ULONGLONG fin = GetTickCount64() + ms; HANDLE p = nullptr; int essais = 0;
    for (;;) { if (HANDLE e = OpenEventW(SYNCHRONIZE, FALSE, PRET)) { bool ok = WaitForSingleObject(e, 100) == WAIT_OBJECT_0; CloseHandle(e); if (ok) break; } else if (!p) { if (!(p = Lancer(L"--applis"))) return false; } else if (WaitForSingleObject(p, 50) == WAIT_OBJECT_0) { CloseHandle(p); p = nullptr; if (++essais >= 2) return false; Sleep(300); }
         if (GetTickCount64() > fin) { if (p) CloseHandle(p); return false; } }
    if (p) CloseHandle(p); return true;
}
void ApplisFin() {
    HWND s = Poste(L"Nacre.Service"); if (!s) return; DWORD pid; GetWindowThreadProcessId(s, &pid); HANDLE p = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, pid); PostMessageW(s, FINIR, 0, 0); if (!p) return;
    if (WaitForSingleObject(p, 8000) != WAIT_OBJECT_0) { TerminateProcess(p, 0); WaitForSingleObject(p, 1000); } CloseHandle(p);
}

// ── Ouverture ──
bool EstPaquet(const wstring& id) { size_t p = id.find(L'!'); return p != wstring::npos && p > 14 && id[p - 14] == L'_' && id.find_first_of(L"\\/ ") == wstring::npos; }
// Ce que dit le manifeste : app de bureau ou non, et l'alias que Windows lui réserve
struct Fiche { bool bureau = false; wstring alias, chemin; };
static wstring Attr(const wstring& x, const wchar_t* n) { size_t p = x.find(wstring(L" ") + n + L"=\""); if (p == wstring::npos) return L""; p = x.find(L'"', p) + 1; size_t f = x.find(L'"', p); return f == wstring::npos ? L"" : x.substr(p, f - p); }
static Fiche Manifeste(const wstring& id) {
    Fiche r; size_t e = id.find(L'!'); wstring fam = id.substr(0, e), app = Bas(id.substr(e + 1)); UINT32 n = 0, l = 0; GetPackagesByPackageFamily(fam.c_str(), &n, nullptr, &l, nullptr); if (!n || !l) return r; vector<PWSTR> v(n); vector<wchar_t> b(l); if (GetPackagesByPackageFamily(fam.c_str(), &n, v.data(), &l, b.data())) return r;
    wchar_t ch[1024]; UINT32 t = 1024; if (GetPackagePathByFullName(v[0], &t, ch)) return r; wstring x = Bas(Utf16(LireFichier(wstring(ch) + L"\\AppxManifest.xml"))); for (auto& z : x) if (z == L'\n' || z == L'\r' || z == L'\t') z = L' ';
    for (size_t p = 0; (p = x.find(L"<application ", p)) != wstring::npos;) {
        size_t f = x.find(L'>', p), g = x.find(L"</application>", p); if (f == wstring::npos) break; if (g == wstring::npos) g = f; wstring s = x.substr(p, f - p), d = x.substr(f, g - f); p = f; if (Attr(s, L"id") != app) continue;
        r.bureau = s.find(L"windows.fulltrustapplication") != wstring::npos || s.find(L"packagedclassicapp") != wstring::npos || s.find(L"win32app") != wstring::npos; wstring exe = Attr(s, L"executable"), autre; r.chemin = wstring(ch) + (exe.empty() ? L"" : L"\\" + exe); int nb = 0;   // à défaut d'alias pour ce programme précis, le seul de l'app (wt.exe pour Terminal)
        for (size_t q = 0; (q = d.find(L"\"windows.appexecutionalias\"", q)) != wstring::npos;) { size_t o = d.rfind(L'<', q), c = d.find(L'>', q), h = d.find(L"extension>", c); if (c == wstring::npos) break; wstring ex = Attr(d.substr(o, c - o), L"executable"), al = Attr(d.substr(c, h == wstring::npos ? h : h - c), L"alias"); q = c; if (al.empty()) continue; if (ex.empty() || ex == exe) { r.alias = al; break; } autre = al; nb++; } if (r.alias.empty() && nb == 1) r.alias = autre;
        break;
    } return r;
}
static HRESULT Activer(const wstring& id, const wstring& args, const wstring& fichier, DWORD& pid) {
    ComPtr<IApplicationActivationManager> m; HRESULT h = CoCreateInstance(CLSID_ApplicationActivationManager, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m)); if (FAILED(h)) return h;
    CoAllowSetForegroundWindow(m.Get(), nullptr); pid = 0;
    if (fichier.empty()) h = m->ActivateApplication(id.c_str(), args.empty() ? nullptr : args.c_str(), AO_NOERRORUI, &pid);
    else { ComPtr<IShellItem> i; ComPtr<IShellItemArray> a; if (SUCCEEDED(h = SHCreateItemFromParsingName(fichier.c_str(), nullptr, IID_PPV_ARGS(&i))) && SUCCEEDED(h = SHCreateShellItemArrayFromShellItem(i.Get(), IID_PPV_ARGS(&a)))) h = m->ActivateForFile(id.c_str(), a.Get(), L"open", &pid); }
    if (pid) AllowSetForegroundWindow(pid); return h;
}
static bool ParAlias(const wstring& id, const wstring& alias, const wstring& args) {
    if (alias.empty() || alias.find_first_of(L"\\/") != wstring::npos) return false; wstring f = Env(L"LOCALAPPDATA") + L"\\Microsoft\\WindowsApps\\" + id.substr(0, id.find(L'!')) + L"\\" + alias;
    wstring l = L"\"" + f + L"\"" + (args.empty() ? L"" : L" " + args); STARTUPINFOW s{ sizeof s }; PROCESS_INFORMATION p{}; if (!CreateProcessW(nullptr, l.data(), nullptr, nullptr, FALSE, 0, nullptr, Env(L"USERPROFILE").c_str(), &s, &p)) { Journal(L"alias refusé (%u) : %s", GetLastError(), alias.c_str()); return false; }
    AllowSetForegroundWindow(p.dwProcessId); CloseHandle(p.hThread); CloseHandle(p.hProcess); Journal(L"app %s : par son alias %s", id.c_str(), alias.c_str()); return true;
}
int FicheMontrer(const wstring& id) { Fiche m = Manifeste(id); Journal(L"fiche %s : %s, alias « %s »", id.c_str(), m.bureau ? L"bureau" : L"Store", m.alias.c_str()); return 0; }
// Une app lancée à la seconde où l'explorateur démarre peut rester sans cadre : sa fenêtre existe, mais nulle part à l'écran.
static bool SansCadre(DWORD pid) {
    struct S { DWORD pid; bool coeur = false, cadre = false; wstring titre; } s{ pid };
    auto voir = [](HWND h, LPARAM l) -> BOOL { auto& s = *(S*)l; wchar_t c[64] = L"", t[200] = L""; GetClassNameW(h, c, 64); DWORD q; GetWindowThreadProcessId(h, &q); if (q == s.pid && !wcscmp(c, L"Windows.UI.Core.CoreWindow")) { s.coeur = true; GetWindowTextW(h, t, 200); s.titre = t; } return TRUE; };
    EnumWindows(voir, (LPARAM)&s); if (!s.coeur) return false;
    EnumWindows([](HWND h, LPARAM l) -> BOOL { auto& s = *(S*)l; wchar_t c[64] = L"", t[200] = L""; GetClassNameW(h, c, 64); if (wcscmp(c, L"ApplicationFrameWindow") || !IsWindowVisible(h)) return TRUE; GetWindowTextW(h, t, 200); if (t[0] && wcsstr(t, s.titre.c_str())) s.cadre = true; return TRUE; }, (LPARAM)&s);
    return !s.cadre;
}
static bool NeeApres(HANDLE p, const FILETIME& t0) { FILETIME c, x, y, z; return GetProcessTimes(p, &c, &x, &y, &z) && CompareFileTime(&c, &t0) > 0; }
wstring CheminPaquet(const wstring& id) { return Manifeste(id).chemin; }
wstring AppDuRaccourci(const wstring& f) {
    ComPtr<IShellLinkW> l; ComPtr<IPersistFile> p; PIDLIST_ABSOLUTE i = nullptr; PWSTR n = nullptr; wstring r; if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) || FAILED(l.As(&p)) || FAILED(p->Load(f.c_str(), STGM_READ)) || l->GetIDList(&i) != S_OK) return r;
    if (SUCCEEDED(SHGetNameFromIDList(i, SIGDN_DESKTOPABSOLUTEPARSING, &n))) { wstring s = n, b = Bas(s); size_t k = b.find(L"{4234d49b-0245-4df3-b780-3893943456e1}\\"); if (k == wstring::npos && (k = b.find(L"shell:appsfolder\\")) != wstring::npos) r = s.substr(k + 17); else if (k != wstring::npos) r = s.substr(k + 39); CoTaskMemFree(n); } ILFree(i); return r;
}
wstring AppDuFichier(wstring& f) {
    wstring b = Bas(f); if (b.size() > 4 && b.substr(b.size() - 4) == L".lnk") { ComPtr<IShellLinkW> l; ComPtr<IPersistFile> p; wchar_t z[MAX_PATH] = L"", a[MAX_PATH] = L""; if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) || FAILED(l.As(&p)) || FAILED(p->Load(f.c_str(), STGM_READ)) || l->GetPath(z, MAX_PATH, nullptr, 0) != S_OK || !*z || (SUCCEEDED(l->GetArguments(a, MAX_PATH)) && *a) || !Existe(z)) return L""; f = z; }
    size_t p = f.rfind(L'.'); if (p == wstring::npos || f.find(L'\\', p) != wstring::npos || (GetFileAttributesW(f.c_str()) & FILE_ATTRIBUTE_DIRECTORY)) return L""; wchar_t id[512] = L""; DWORD n = 512; if (SUCCEEDED(AssocQueryStringW(ASSOCF_NONE, ASSOCSTR_APPID, f.c_str() + p, L"open", id, &n))) return id;
    n = 512; if (SUCCEEDED(AssocQueryStringW(ASSOCF_NONE, ASSOCSTR_EXECUTABLE, f.c_str() + p, L"open", id, &n)) && Bas(NomDe(id)) == L"openwith.exe") ApplisPretes(12000); return L"";      // la question « ouvrir avec » de Windows a besoin de l'explorateur
}
// Sa capture passe par l'explorateur : sans lui, « Nouveau » ne fait rien
static bool VeutCoulisse(const wstring& id) { return Bas(id).rfind(L"microsoft.screensketch_", 0) == 0; }
HRESULT LancerPaquet(const wstring& id, const wstring& args, const wstring& fichier) {
    Journal(L"ouvrir %s%s", id.c_str(), fichier.empty() ? L"" : (L" avec " + NomDe(fichier)).c_str()); Fiche m = Manifeste(id); bool capture = VeutCoulisse(id), froid = !Poste(L"Nacre.Service"); if (capture) { ApplisPretes(12000); if (froid) Sleep(600); }
    if (m.bureau && ParAlias(id, m.alias, fichier.empty() ? args : L"\"" + fichier + L"\"")) return S_OK;
    bool la = ApplisPretes(25000); if (froid && la) Sleep(1500);      // le temps que l'explorateur sache encadrer une app
    HRESULT h = E_FAIL; DWORD pid = 0; FILETIME t0; GetSystemTimeAsFileTime(&t0); for (int i = 0; i < 3 && FAILED(h); i++) { if (i) Sleep(700); h = Activer(id, args, fichier, pid); Journal(L"app %s : 0x%08x%s", id.c_str(), h, la ? L"" : L" (sans coulisse)"); }
    for (int e = 0; e < 2 && la && SUCCEEDED(h) && pid; e++) {      // jamais une app qui tournait déjà
        Sleep(800); bool sans = true; for (int i = 0; i < 8 && (sans = SansCadre(pid)); i++) Sleep(250); if (!sans) break;
        HANDLE p = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid); if (!p) break; bool a = NeeApres(p, t0);
        if (a) { TerminateProcess(p, 0); WaitForSingleObject(p, 2000); } CloseHandle(p); if (!a) break; Sleep(400); h = Activer(id, args, fichier, pid); Journal(L"app %s : sans cadre, relancée, 0x%08x", id.c_str(), h);
    } return h;
}
