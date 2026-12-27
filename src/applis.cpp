// Apps du Store. Windows les ouvre par un service (« Immersive Shell ») qui vit d'ordinaire dans explorer.exe, et qui
// n'accepte de démarrer que dans le programme propriétaire de la fenêtre du bureau (GetShellWindow).
// Nacre le fait vivre dans un processus à part, à la première app qui en a besoin : l'interface lui cède alors cette
// fenêtre, et la reprend s'il s'arrête.
#include "applis.h"
#include <shobjidl.h>
#include <appmodel.h>

static const CLSID ATELIER = { 0xc71c41f1, 0xddad, 0x42dc, { 0xa8, 0xfc, 0xf5, 0xbf, 0xc6, 0x1d, 0xf9, 0x57 } };
struct __declspec(uuid("00000000-0000-0000-0000-000000000000")) ICommande : IUnknown { virtual HRESULT __stdcall Start() = 0; virtual HRESULT __stdcall Stop() = 0; virtual HRESULT __stdcall SetCreationBehavior(IUnknown*) = 0; };
struct __declspec(uuid("1c56b3e4-e6ea-4ced-8a74-73b72c6bd435")) IAtelier : IUnknown { virtual HRESULT __stdcall Creer(ICommande** c) = 0; };
static const wchar_t *PRET = L"Nacre.Applis.Pret", *UN = L"Nacre.Applis", *CLASSE = L"Nacre.Coquille"; enum { CEDER = WM_APP + 1, FINIR = WM_APP + 2, REPRENDRE = WM_APP + 3 };

// ── La fenêtre du bureau ──
static HWND g_coq = nullptr;
static bool Prendre(const wchar_t* titre) {
    auto f = (BOOL(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetShellWindow"); if (!f) return false; if (!g_coq) g_coq = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, CLASSE, titre, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (f(g_coq)) return true; DestroyWindow(g_coq); g_coq = nullptr; return false;
}
static HWND g_poste = nullptr;                           // reçoit les demandes, ne bouge pas
static LRESULT CALLBACK ProcPoste(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == CEDER) {                                    // le service démarre : la place est à lui jusqu'à sa fin
        if (g_coq) { DestroyWindow(g_coq); g_coq = nullptr; }
        if (HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)w)) std::thread([p, h] { WaitForSingleObject(p, INFINITE); CloseHandle(p); PostMessageW(h, REPRENDRE, 0, 0); }).detach(); return 1;
    }
    if (m == REPRENDRE) { Journal(L"service des apps arrêté, fenêtre du bureau %s", Prendre(L"interface") ? L"reprise" : L"perdue"); return 0; }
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

// ── Le service ──
int HoteApplis() {
    HANDLE un = CreateMutexW(nullptr, TRUE, UN); if (GetLastError() == ERROR_ALREADY_EXISTS) return 0; (void)un; HANDLE pret = CreateEventW(nullptr, TRUE, FALSE, PRET); Classes(L"Nacre.Service");
    DWORD_PTR r; if (HWND p = Poste(L"Nacre.Poste")) SendMessageTimeoutW(p, CEDER, GetCurrentProcessId(), 0, SMTO_ABORTIFHUNG, 4000, &r); bool la = false; for (int i = 0; i < 40 && !(la = Prendre(L"applis")); i++) Sleep(50);
    ComPtr<IAtelier> a; ComPtr<ICommande> c; HRESULT h = CoCreateInstance(ATELIER, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&a)), h2 = E_FAIL, h3 = E_FAIL; if (SUCCEEDED(h)) h2 = a->Creer(&c); if (SUCCEEDED(h2) && c) h3 = c->Start();
    Journal(L"service des apps : bureau %d, 0x%08x 0x%08x 0x%08x", la, h, h2, h3); if (FAILED(h3)) return 1; SetEvent(pret);
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } ResetEvent(pret); c->Stop(); return 0;
}
bool ApplisPretes(int ms) {
    if (g_essai) return false; ULONGLONG fin = GetTickCount64() + ms; HANDLE p = nullptr; int essais = 0;
    for (;;) { if (HANDLE e = OpenEventW(SYNCHRONIZE, FALSE, PRET)) { bool ok = WaitForSingleObject(e, 100) == WAIT_OBJECT_0; CloseHandle(e); if (ok) break; } else if (!p) { if (!(p = Lancer(L"--applis"))) return false; } else if (WaitForSingleObject(p, 50) == WAIT_OBJECT_0) { CloseHandle(p); p = nullptr; if (++essais >= 3) return false; Sleep(300); }   // il lui arrive de tomber au tout premier démarrage
         if (GetTickCount64() > fin) { if (p) CloseHandle(p); return false; } }
    if (p) CloseHandle(p); return true;
}
void ApplisFin() {
    HWND s = Poste(L"Nacre.Service"); if (!s) return; DWORD pid; GetWindowThreadProcessId(s, &pid); HANDLE p = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, pid); PostMessageW(s, FINIR, 0, 0); if (!p) return;
    if (WaitForSingleObject(p, 4000) != WAIT_OBJECT_0) { TerminateProcess(p, 0); WaitForSingleObject(p, 1000); } CloseHandle(p);
}

// ── Ouverture ──
bool EstPaquet(const wstring& id) { size_t p = id.find(L'!'); return p != wstring::npos && p > 14 && id[p - 14] == L'_' && id.find_first_of(L"\\/ ") == wstring::npos; }
// Une app de bureau empaquetée se passe du service ; son manifeste le dit
static bool DeBureau(const wstring& id) {
    size_t e = id.find(L'!'); wstring fam = id.substr(0, e), app = id.substr(e + 1); UINT32 n = 0, l = 0; GetPackagesByPackageFamily(fam.c_str(), &n, nullptr, &l, nullptr); if (!n || !l) return false; vector<PWSTR> v(n); vector<wchar_t> b(l); if (GetPackagesByPackageFamily(fam.c_str(), &n, v.data(), &l, b.data())) return false;
    wchar_t ch[1024]; UINT32 t = 1024; if (GetPackagePathByFullName(v[0], &t, ch)) return false; wstring x = Bas(Utf16(LireFichier(wstring(ch) + L"\\AppxManifest.xml"))); size_t p = 0; wstring c = L"id=\"" + Bas(app) + L"\"";
    for (auto& z : x) if (z == L'\n' || z == L'\r' || z == L'\t') z = L' '; while ((p = x.find(L"<application ", p)) != wstring::npos) { size_t f = x.find(L'>', p); if (f == wstring::npos) break; wstring s = x.substr(p, f - p); p = f; if (s.find(c) != wstring::npos) return s.find(L"windows.fulltrustapplication") != wstring::npos || s.find(L"packagedclassicapp") != wstring::npos || s.find(L"win32app") != wstring::npos; } return false;
}
static HRESULT Activer(const wstring& id, const wstring& args) {
    ComPtr<IApplicationActivationManager> m; HRESULT h = CoCreateInstance(CLSID_ApplicationActivationManager, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m)); if (FAILED(h)) return h;
    CoAllowSetForegroundWindow(m.Get(), nullptr); DWORD pid = 0; h = m->ActivateApplication(id.c_str(), args.empty() ? nullptr : args.c_str(), AO_NOERRORUI, &pid); if (pid) AllowSetForegroundWindow(pid); return h;
}
HRESULT LancerPaquet(const wstring& id, const wstring& args) {
    bool bureau = DeBureau(id), la = !bureau && ApplisPretes(12000); HRESULT h = Activer(id, args); Journal(L"app %s : 0x%08x%s", id.c_str(), h, bureau ? L" (bureau)" : la ? L"" : L" (sans service)");
    if (FAILED(h) && bureau && ApplisPretes(12000)) { h = Activer(id, args); Journal(L"app %s, avec le service : 0x%08x", id.c_str(), h); } else for (int i = 0; FAILED(h) && la && i < 3; i++) { Sleep(700); h = Activer(id, args); Journal(L"app %s, essai %d : 0x%08x", id.c_str(), i + 2, h); } return h;
}
