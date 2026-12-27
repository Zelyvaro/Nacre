// Zone de notification : Nacre tient la place de Shell_TrayWnd et reçoit les icônes des apps.
#include "interface.h"

vector<Icone> g_plateau;
static HWND g_tray = nullptr;

// Ce que Shell_NotifyIcon envoie : toujours la forme 32 bits, même depuis une app 64 bits.
#pragma pack(push, 4)
struct Nid32 {
    DWORD cbSize, hWnd, uID, uFlags, uCallbackMessage, hIcon; WCHAR szTip[128]; DWORD dwState, dwStateMask;
    WCHAR szInfo[256]; DWORD uVersion; WCHAR szInfoTitle[64]; DWORD dwInfoFlags; GUID guidItem; DWORD hBalloonIcon;
};
struct TrayData { DWORD signature, message; Nid32 nid; };
struct IdData { DWORD signature, message, cbSize, pad, hWnd, uID; GUID guid; };
struct AppBar32 { DWORD cbSize, hWnd, uCallbackMessage, uEdge; RECT rc; LONGLONG lParam; DWORD message, pad; ULONGLONG hMem; DWORD pid; };
#pragma pack(pop)

static Icone* Trouver(HWND h, UINT id, const GUID* g) {
    for (auto& i : g_plateau) if (g ? (i.aGuid && IsEqualGUID(i.guid, *g)) : (i.h == h && i.id == id)) return &i;
    return nullptr;
}
static LRESULT Recevoir(const TrayData& d, DWORD taille) {
    const Nid32& n = d.nid; if (taille < offsetof(TrayData, nid.szTip)) return FALSE;
    HWND h = (HWND)(LONG_PTR)(LONG)n.hWnd; const GUID* g = (n.uFlags & NIF_GUID) && n.cbSize >= offsetof(Nid32, hBalloonIcon) ? &n.guidItem : nullptr;
    Icone* i = Trouver(h, n.uID, g);
    if (d.message == NIM_DELETE) { if (!i) return FALSE; g_plateau.erase(g_plateau.begin() + (i - g_plateau.data())); return TRUE; }
    if (d.message == NIM_SETVERSION) { if (!i) return FALSE; i->version = n.uVersion; return TRUE; }
    if (d.message == NIM_SETFOCUS) return TRUE;
    if (d.message == NIM_ADD) { if (i) return FALSE; if (!IsWindow(h)) return FALSE; Icone x{}; x.h = h; x.id = n.uID; if (g) { x.guid = *g; x.aGuid = true; } g_plateau.push_back(x); i = &g_plateau.back(); }
    else if (d.message != NIM_MODIFY || !i) return FALSE;
    if (g) { i->h = h; i->id = n.uID; }
    if (n.uFlags & NIF_MESSAGE) i->msg = n.uCallbackMessage;
    if (n.uFlags & NIF_ICON) i->img = BitmapDe((HICON)(LONG_PTR)(LONG)n.hIcon);
    if (n.uFlags & NIF_TIP) i->infobulle = wstring(n.szTip, wcsnlen(n.szTip, 128));
    if (n.uFlags & NIF_STATE) if (n.dwStateMask & NIS_HIDDEN) i->cachee = (n.dwState & NIS_HIDDEN) != 0;
    if ((n.uFlags & NIF_INFO) && n.szInfo[0]) {
        DWORD pid = 0; GetWindowThreadProcessId(h, &pid); wstring x = Bas(CheminDuProcessus(pid)), t(n.szInfoTitle, wcsnlen(n.szInfoTitle, 64)), b(n.szInfo, wcsnlen(n.szInfo, 256)), nom = NomDe(x);
        for (auto& a : g_apps) if (!a.exe.empty() && a.exe == x) nom = a.nom;
        Icone c = *i; Avis_(nom, t.empty() ? nom : t, b, x, [c] { PostMessageW(c.h, c.msg, c.version >= 4 ? 0 : c.id, c.version >= 4 ? MAKELPARAM(NIN_BALLOONUSERCLICK, c.id) : NIN_BALLOONUSERCLICK); });
    }
    return TRUE;
}
void PlateauClic(const Icone& i, int b, int x, int y) {
    if (!IsWindow(i.h)) { for (auto k = g_plateau.begin(); k != g_plateau.end(); ++k) if (k->h == i.h && k->id == i.id) { g_plateau.erase(k); break; } return; }
    DWORD pid; GetWindowThreadProcessId(i.h, &pid); AllowSetForegroundWindow(pid);
    auto env = [&](UINT m) { if (i.version >= 4) SendNotifyMessageW(i.h, i.msg, MAKEWPARAM(x, y), MAKELPARAM(m, i.id)); else SendNotifyMessageW(i.h, i.msg, i.id, m); };
    if (b == 0) { env(WM_LBUTTONDOWN); env(WM_LBUTTONUP); if (i.version >= 3) env(NIN_SELECT); }
    else { env(WM_RBUTTONDOWN); env(WM_RBUTTONUP); if (i.version >= 3) env(WM_CONTEXTMENU); }
}
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COPYDATA) {
        auto c = (COPYDATASTRUCT*)l; if (!c || !c->lpData) return 0;
        if (c->dwData == 1 && c->cbData >= 32) { TrayData d{}; memcpy(&d, c->lpData, std::min<size_t>(sizeof d, c->cbData)); return Recevoir(d, c->cbData); }
        if (c->dwData == 3 && c->cbData >= sizeof(IdData)) {         // où est l'icône ? au bas de l'écran
            RECT r = Moniteurs()[0].r; auto d = (IdData*)c->lpData; int x = r.right - 200, y = r.bottom - 40;
            return d->message == 1 ? MAKELPARAM(x, y) : MAKELPARAM(24, 24);
        }
        if (c->dwData == 0 && c->cbData >= sizeof(AppBar32) - 4) {
            auto d = (AppBar32*)c->lpData; if (d->message == ABM_GETSTATE) return R.cacher ? ABS_AUTOHIDE : 0;
            if (d->message == ABM_GETTASKBARPOS) return TRUE;
            return d->message == ABM_NEW || d->message == ABM_SETPOS || d->message == ABM_QUERYPOS;
        }
        return 0;
    }
    if (m == WM_CLOSE) return 0;
    return DefWindowProcW(h, m, w, l);
}
static void Creer() {
    WNDCLASSW c{}; c.lpfnWndProc = Proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"Shell_TrayWnd"; RegisterClassW(&c);
    c.lpfnWndProc = DefWindowProcW; c.lpszClassName = L"TrayNotifyWnd"; RegisterClassW(&c);
    RECT r = Moniteurs()[0].r;
    g_tray = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"Shell_TrayWnd", L"", WS_POPUP, r.left, r.bottom - R.taille, r.right - r.left, R.taille, nullptr, nullptr, c.hInstance, nullptr);
    CreateWindowExW(0, L"TrayNotifyWnd", L"", WS_CHILD, 0, 0, 1, 1, g_tray, nullptr, c.hInstance, nullptr);
    ChangeWindowMessageFilterEx(g_tray, WM_COPYDATA, MSGFLT_ALLOW, nullptr); SetWindowPos(g_tray, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SendNotifyMessageW(HWND_BROADCAST, RegisterWindowMessageW(L"TaskbarCreated"), 0, 0);
}
void PlateauDebut() { if (!g_essai) Creer(); }
void PlateauCeder() { if (g_tray) DestroyWindow(g_tray); g_tray = nullptr; }
void PlateauDevant() { if (g_essai) return; if (!g_tray) Creer(); else SetWindowPos(g_tray, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
