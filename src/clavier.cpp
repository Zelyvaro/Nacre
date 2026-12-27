// Raccourcis Windows, touches volume, réseau. Aucun crochet clavier en jeu : le seul vit le temps d'un Win + flèche.
#include "interface.h"
#include <winsock2.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <netioapi.h>

int g_reseau = 1;
enum { K_FICHIERS = 1, K_EXEC, K_BUREAU, K_CHERCHER, K_VOLET, K_CAL, K_PARAM, K_MENU2, K_REDUIRE, K_CAPTURE, K_IMPR, K_TAB, K_TABAR, K_TABWIN, K_PROJ, K_TACHES, K_HAUT, K_BAS, K_GAUCHE, K_DROITE, K_MGAUCHE, K_MDROITE, K_PRESSE, K_EMOJI, K_CHIFFRE = 100 };

static bool g_fleches = false;
void LibererRaccourcis();
// Windows retient Win + flèches avant l'écoute brute. Un crochet les voit, mais il n'existe que tant que la touche Windows est enfoncée :
// jamais en jeu. Il laisse passer la touche, sinon Windows croirait la touche Windows pressée seule et ouvrirait le menu.
static HHOOK g_crochet = nullptr;
static bool WinTenue() { return GetAsyncKeyState(VK_LWIN) < 0 || GetAsyncKeyState(VK_RWIN) < 0; }
static LRESULT CALLBACK Crochet(int c, WPARAM w, LPARAM l) {
    if (c == HC_ACTION && (w == WM_KEYDOWN || w == WM_SYSKEYDOWN)) {
        UINT k = ((KBDLLHOOKSTRUCT*)l)->vkCode;
        if (k >= VK_LEFT && k <= VK_DOWN && WinTenue() && GetAsyncKeyState(VK_CONTROL) >= 0 && GetAsyncKeyState(VK_MENU) >= 0) {
            bool maj = GetAsyncKeyState(VK_SHIFT) < 0; DansInterface([k, maj] { RangerTouche(k, maj); });
        }
    }
    return CallNextHookEx(nullptr, c, w, l);
}
void ClavierBrut(LPARAM l) {
    RAWINPUT r; UINT n = sizeof r; if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &r, &n, sizeof(RAWINPUTHEADER)) == (UINT)-1 || r.header.dwType != RIM_TYPEKEYBOARD) return;
    USHORT k = r.data.keyboard.VKey; bool haut = r.data.keyboard.Flags & RI_KEY_BREAK, win = k == VK_LWIN || k == VK_RWIN;
    if (win && !haut) { if (!g_crochet && !(g_crochet = SetWindowsHookExW(WH_KEYBOARD_LL, Crochet, GetModuleHandleW(nullptr), 0))) Journal(L"flèches : refusées (%u)", GetLastError()); }
    else if (g_crochet && (win || !WinTenue())) { UnhookWindowsHookEx(g_crochet); g_crochet = nullptr; }   // aussi après Win + L, où le relâchement nous échappe
}
void ClavierDebut(HWND h) {
    RegisterShellHookWindow(h);
    if (g_essai) return;
    // la touche Windows seule arrive ici, comme pour l'explorateur
    if (auto f = (BOOL(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetTaskmanWindow")) if (!f(h)) Journal(L"touche Windows : refusée (%u)", GetLastError());
    struct { int id; UINT mod, vk; } t[] = {
        { K_FICHIERS, MOD_WIN, 'E' }, { K_EXEC, MOD_WIN, 'R' }, { K_BUREAU, MOD_WIN, 'D' }, { K_CHERCHER, MOD_WIN, 'S' }, { K_VOLET, MOD_WIN, 'A' }, { K_CAL, MOD_WIN, 'N' },
        { K_PARAM, MOD_WIN, 'I' }, { K_MENU2, MOD_WIN, 'X' }, { K_REDUIRE, MOD_WIN, 'M' }, { K_CAPTURE, MOD_WIN | MOD_SHIFT, 'S' }, { K_IMPR, 0, VK_SNAPSHOT }, { K_TAB, MOD_ALT, VK_TAB }, { K_TABAR, MOD_ALT | MOD_SHIFT, VK_TAB },
        { K_TABWIN, MOD_WIN, VK_TAB }, { K_PROJ, MOD_WIN, 'P' }, { K_TACHES, MOD_CONTROL | MOD_SHIFT, VK_ESCAPE }, { K_HAUT, MOD_WIN, VK_UP }, { K_BAS, MOD_WIN, VK_DOWN }, { K_GAUCHE, MOD_WIN, VK_LEFT }, { K_DROITE, MOD_WIN, VK_RIGHT },
        { K_PRESSE, MOD_WIN, 'V' }, { K_EMOJI, MOD_WIN, VK_OEM_PERIOD }, { K_MGAUCHE, MOD_WIN | MOD_SHIFT, VK_LEFT }, { K_MDROITE, MOD_WIN | MOD_SHIFT, VK_RIGHT } };
    LibererRaccourcis(); int rate = 0; for (auto& k : t) if (!RegisterHotKey(h, k.id, k.mod, k.vk)) {
        rate++; Journal(L"raccourci %d refusé", k.id);
        if (k.id >= K_HAUT && k.id <= K_MDROITE) g_fleches = true;
    }
    // Windows garde Win + flèches pour lui sans rien en faire : on les écoute à côté, sans passer devant les autres apps
    if (g_fleches) { RAWINPUTDEVICE d{ 1, 6, RIDEV_INPUTSINK, h }; if (!RegisterRawInputDevices(&d, 1, sizeof d)) Journal(L"flèches : écoute refusée (%u)", GetLastError()); else Journal(L"flèches : écoute en place"); }
    for (int i = 1; i <= 9; i++) RegisterHotKey(h, K_CHIFFRE + i, MOD_WIN, '0' + i);
    Journal(L"clavier prêt, %d raccourci(s) refusé(s)", rate);
}
void ClavierRaccourci(int id) {
    switch (id) {
    case K_FICHIERS: Ouvrir(L"explorer.exe"); break;
    case K_PRESSE: PresseBasculer(); break; case K_EMOJI: EmojisBasculer(); break;
    case K_EXEC: MenuBasculer(L">"); break;
    case K_BUREAU: BureauMontrer(); break;
    case K_CHERCHER: MenuBasculer(); break;
    case K_VOLET: VoletBasculer(); break;
    case K_CAL: CalendrierBasculer(); break;
    case K_PARAM: Ouvrir(L"ms-settings:"); break;
    case K_MENU2: { POINT p; GetCursorPos(&p); auto m = MoniteurDe(p); MenuAlim(m.r.left + 8, m.r.bottom - R.taille - 14); break; }
    case K_REDUIRE: for (auto& f : g_fen) ShowWindowAsync(f.h, SW_SHOWMINNOACTIVE); break;
    case K_CAPTURE: case K_IMPR: CaptureEcran(); break;
    case K_TAB: case K_TABWIN: BasculeSuivante(false); break;
    case K_TABAR: BasculeSuivante(true); break;
    case K_PROJ: Ouvrir(L"DisplaySwitch.exe"); break;
    case K_TACHES: Ouvrir(L"taskmgr.exe"); break;
    case K_HAUT: RangerTouche(VK_UP, false); break; case K_BAS: RangerTouche(VK_DOWN, false); break;
    case K_GAUCHE: RangerTouche(VK_LEFT, false); break; case K_DROITE: RangerTouche(VK_RIGHT, false); break;
    case K_MGAUCHE: RangerTouche(VK_LEFT, true); break; case K_MDROITE: RangerTouche(VK_RIGHT, true); break;
    default: if (id > K_CHIFFRE && id < K_CHIFFRE + 10) { auto g = Groupes(); size_t i = id - K_CHIFFRE - 1; if (i < g.size()) { if (!g[i].membres.empty()) BarrePochette(g[i].id); else if (g[i].fen.empty()) LancerApp(g[i].id); else Basculer(g[i].fen[0].h); } }
    }
}
void CaptureEcran() { Outil(L"--capture"); }
void CommandeApp(int c) {
    switch (c) {
    case APPCOMMAND_VOLUME_UP: case APPCOMMAND_VOLUME_DOWN: if (Muet()) MuetMettre(false); VolumeMettre(roundf(Volume() * 50 + (c == APPCOMMAND_VOLUME_UP ? 1 : -1)) / 50); break;
    case APPCOMMAND_VOLUME_MUTE: MuetMettre(!Muet()); break;
    case APPCOMMAND_MEDIA_PLAY_PAUSE: case APPCOMMAND_MEDIA_PLAY: case APPCOMMAND_MEDIA_PAUSE: MediaAction(0); return;
    case APPCOMMAND_MEDIA_NEXTTRACK: MediaAction(1); return;
    case APPCOMMAND_MEDIA_PREVIOUSTRACK: MediaAction(2); return;
    default: return;
    }
    float v = Muet() ? 0 : Volume(); Pastille(v < .005f ? "muet" : v < .5f ? "sonbas" : "son", Format(L"%d", (int)lroundf(v * 100)), v); BarresRedessiner();
}

// ── Réseau ──
static int LireReseau() {
    DWORD i = 0; if (GetBestInterface(0x08080808, &i) != NO_ERROR) return 0;
    MIB_IF_ROW2 r{}; r.InterfaceIndex = i; if (GetIfEntry2(&r) != NO_ERROR || r.MediaConnectState == MediaConnectStateDisconnected) return 0;
    return r.Type == IF_TYPE_IEEE80211 ? 2 : 1;
}
void ReseauDebut(HWND) {
    g_reseau = LireReseau(); HANDLE n;
    NotifyIpInterfaceChange(AF_UNSPEC, [](PVOID, PMIB_IPINTERFACE_ROW, MIB_NOTIFICATION_TYPE) { int r = LireReseau(); if (r != g_reseau) DansInterface([r] { g_reseau = r; BarresRedessiner(); }); }, nullptr, FALSE, &n);
}
