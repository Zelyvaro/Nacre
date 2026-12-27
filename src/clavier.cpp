// Raccourcis Windows, touches volume, réseau. Aucun crochet clavier en jeu : le seul vit le temps d'un Win + flèche.
#include "panneau.h"
#include <winsock2.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <netioapi.h>

int g_reseau = 1;
enum { K_FICHIERS = 1, K_EXEC, K_BUREAU, K_CHERCHER, K_VOLET, K_CAL, K_PARAM, K_MENU2, K_REDUIRE, K_CAPTURE, K_IMPR, K_TAB, K_TABAR, K_TABWIN, K_PROJ, K_TACHES, K_HAUT, K_BAS, K_GAUCHE, K_DROITE, K_MGAUCHE, K_MDROITE, K_DISPO, K_PRESSE, K_EMOJI, K_IDEE, K_CHIFFRE = 100 };

static bool g_fleches = false;
void LibererRaccourcis();
// Windows retient Win + flèches avant l'écoute brute. Un crochet les voit, mais il n'existe que tant que la touche Windows est enfoncée :
// jamais en jeu. Il laisse passer la touche, sinon Windows croirait la touche Windows pressée seule et ouvrirait le menu.
static HHOOK g_crochet = nullptr; static const wchar_t* SESSION = L"Software\\Nacre\\Session";      // clé volatile : oubliée à la fermeture de session
static bool g_cedee = false, g_crochetWin = false, g_seule = false; static const ULONG_PTR MARQUE = 0x4E414352;
static bool WinTenue() { return GetAsyncKeyState(VK_LWIN) < 0 || GetAsyncKeyState(VK_RWIN) < 0; }
static bool g_prises = false; void ClavierRaccourci(int id);
// La touche Windows ouvre et referme le menu. Un même appui peut arriver par plusieurs voies (Windows, crochet, écoute), et le menu peut s'être fermé
// tout seul entre l'appui et le relâchement : ce qu'il était au moment de l'appui décide, une seule fois.
static bool g_tenue = false, g_brutSeule = false, g_traite = false, g_precedent = false, g_avant = false; static DWORD g_bas = 0, g_haut = 0, g_dernier = 0; double g_menuPerdu = -10;
// quand : l'heure de la touche elle-même, pas celle où on la lit ; un PC qui rame ne compte donc pas deux fois le même appui
static bool Apres(DWORD a, DWORD b) { return (int)(a - b) >= 0; }
static void Trace(const wchar_t* q, DWORD t) { static bool la = !RegLire(HKEY_CURRENT_USER, L"Software\\Nacre", L"Trace").empty(); if (la) { auto m = MenuSurface(); Journal(L"trace %s à %u, lu %u, seule %d, crochet %d : menu %d, tenue %d, avant %d, servi %d", q, t, GetTickCount(), g_seule, g_crochet != nullptr, m && m->visible, g_tenue, g_avant, g_traite); } }
void ToucheMenu(DWORD quand) {
    // les touches déjà frappées d'abord : un signal ne vaut un nouvel appui que si la touche est vraiment redescendue
    MSG x; while (PeekMessageW(&x, nullptr, WM_INPUT, WM_INPUT, PM_REMOVE)) DispatchMessageW(&x);
    // Windows annonce l'appui jusqu'à 1,7 s après le relâchement quand le PC rame
    Trace(L"signal", quand); bool appui = g_bas && Apres(quand, g_bas) && (g_tenue || Apres(g_haut + 2500, quand)); if (appui) { if (g_traite) return; g_traite = true; } else if (g_precedent && !Apres(quand, g_bas)) return;
    if (ArretLa()) { ArretFermer(); return; } auto m = MenuSurface(); bool la = m && m->visible;
    if (appui ? g_avant : la) { if (la) m->Cacher(); } else if (!la) MenuBasculer();
    Trace(L"fait", quand);
}
static bool CtrlMaj() { return GetAsyncKeyState(VK_CONTROL) < 0 && GetAsyncKeyState(VK_SHIFT) < 0 && GetAsyncKeyState(VK_MENU) >= 0; }
static LRESULT CALLBACK Crochet(int c, WPARAM w, LPARAM l) {
    if (c == HC_ACTION && g_crochetWin && ((KBDLLHOOKSTRUCT*)l)->dwExtraInfo != MARQUE) {
        UINT k = ((KBDLLHOOKSTRUCT*)l)->vkCode; bool win = k == VK_LWIN || k == VK_RWIN, haut = w == WM_KEYUP || w == WM_SYSKEYUP;
        if (!win) g_seule = false;
        else if (haut && g_seule) {      // une touche muette avant le relâchement : Windows n'ouvre pas son propre menu
            g_seule = false; INPUT t[3]{}; for (auto& x : t) { x.type = INPUT_KEYBOARD; x.ki.dwExtraInfo = MARQUE; x.ki.wVk = 0xE8; } t[1].ki.dwFlags = KEYEVENTF_KEYUP; t[2].ki.wVk = (WORD)k; t[2].ki.wScan = (WORD)MapVirtualKeyW(k, 0); t[2].ki.dwFlags = KEYEVENTF_KEYUP | KEYEVENTF_EXTENDEDKEY;
            Trace(L"crochet", ((KBDLLHOOKSTRUCT*)l)->time); if (SendInput(3, t, sizeof(INPUT)) == 3) { DWORD q = ((KBDLLHOOKSTRUCT*)l)->time; DansInterface([q] { ToucheMenu(q); }); return 1; }
        }
    }
    if (c == HC_ACTION && (w == WM_KEYDOWN || w == WM_SYSKEYDOWN)) {
        UINT k = ((KBDLLHOOKSTRUCT*)l)->vkCode;
        // Windows garde ces deux raccourcis pour ses propres fenêtres : avalés ici, ils ouvrent celles de Nacre
        if (g_prises && R.outils && k == VK_ESCAPE && CtrlMaj()) { DansInterface([] { ClavierRaccourci(K_TACHES); }); return 1; }
        if (g_prises && k == 'P' && WinTenue() && !CtrlMaj()) { INPUT t[2]{}; for (auto& x : t) { x.type = INPUT_KEYBOARD; x.ki.dwExtraInfo = MARQUE; x.ki.wVk = 0xE8; } t[1].ki.dwFlags = KEYEVENTF_KEYUP; SendInput(2, t, sizeof(INPUT)); g_seule = false; DansInterface([] { ClavierRaccourci(K_PROJ); }); return 1; }
        if (k >= VK_LEFT && k <= VK_DOWN && WinTenue() && GetAsyncKeyState(VK_CONTROL) >= 0 && GetAsyncKeyState(VK_MENU) >= 0) {
            bool maj = GetAsyncKeyState(VK_SHIFT) < 0; DansInterface([k, maj] { RangerTouche(k, maj); });
        }
    }
    return CallNextHookEx(nullptr, c, w, l);
}
void ClavierBrut(LPARAM l) {
    RAWINPUT r; UINT n = sizeof r; if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &r, &n, sizeof(RAWINPUTHEADER)) == (UINT)-1 || r.header.dwType != RIM_TYPEKEYBOARD) { Trace(L"écoute vide", GetMessageTime()); return; }
    USHORT k = r.data.keyboard.VKey; bool haut = r.data.keyboard.Flags & RI_KEY_BREAK, win = k == VK_LWIN || k == VK_RWIN;
    DWORD t = GetMessageTime(); if (win) Trace(haut ? L"haut" : L"bas", t); else if (!haut) Trace(L"autre", k);
    if (win && !haut) {
        if (!g_tenue || t - g_dernier > 1200) { auto m = MenuSurface(); g_tenue = g_brutSeule = true; g_bas = t; g_precedent = g_traite; g_traite = false; g_avant = ArretLa() || (m && m->visible) || Maintenant() - g_menuPerdu < .3; }
        g_dernier = t;
    } else if (win) { bool seule = g_tenue && g_brutSeule; if (g_tenue) g_haut = t; g_tenue = false; if (seule && g_avant) ToucheMenu(t);
        // le PC s'est figé pendant l'appui : Windows a sauté le crochet et n'annoncera peut-être rien
        else if (seule && GetTickCount() - t > 100) Plus_tard(150, [t] { if (g_haut == t && !g_traite && !g_tenue) ToucheMenu(t); }); }
    else if (!haut && k != 0xE8 && k != 0xFF) { g_brutSeule = false; if (!WinTenue()) g_tenue = false; }
    if (g_prises && !win && !haut && !g_crochet && CtrlMaj()) { g_crochet = SetWindowsHookExW(WH_KEYBOARD_LL, Crochet, GetModuleHandleW(nullptr), 0); return; }
    if (win && !haut) { if (!g_crochet) g_seule = true; if (!g_crochet && !(g_crochet = SetWindowsHookExW(WH_KEYBOARD_LL, Crochet, GetModuleHandleW(nullptr), 0))) Journal(L"flèches : refusées (%u)", GetLastError()); }
    else if (g_crochet && (win || !WinTenue()) && (win || !CtrlMaj())) { UnhookWindowsHookEx(g_crochet); g_crochet = nullptr; }   // aussi après Win + L, où le relâchement nous échappe
}
static bool Ecouter(HWND h) { RAWINPUTDEVICE d{ 1, 6, RIDEV_INPUTSINK, h }; return RegisterRawInputDevices(&d, 1, sizeof d); }
static HWND g_clav = nullptr;
static const struct { int id; UINT mod, vk; } TOUCHES[] = {
        { K_FICHIERS, MOD_WIN, 'E' }, { K_EXEC, MOD_WIN, 'R' }, { K_BUREAU, MOD_WIN, 'D' }, { K_CHERCHER, MOD_WIN, 'S' }, { K_VOLET, MOD_WIN, 'A' }, { K_CAL, MOD_WIN, 'N' },
        { K_PARAM, MOD_WIN, 'I' }, { K_MENU2, MOD_WIN, 'X' }, { K_REDUIRE, MOD_WIN, 'M' }, { K_CAPTURE, MOD_WIN | MOD_SHIFT, 'S' }, { K_IMPR, 0, VK_SNAPSHOT }, { K_TAB, MOD_ALT, VK_TAB }, { K_TABAR, MOD_ALT | MOD_SHIFT, VK_TAB },
        { K_TABWIN, MOD_WIN, VK_TAB }, { K_PROJ, MOD_WIN, 'P' }, { K_TACHES, MOD_CONTROL | MOD_SHIFT, VK_ESCAPE }, { K_HAUT, MOD_WIN, VK_UP }, { K_BAS, MOD_WIN, VK_DOWN }, { K_GAUCHE, MOD_WIN, VK_LEFT }, { K_DROITE, MOD_WIN, VK_RIGHT },
        { K_DISPO, MOD_WIN, 'Z' }, { K_PRESSE, MOD_WIN, 'V' }, { K_EMOJI, MOD_WIN, VK_OEM_PERIOD }, { K_IDEE, MOD_WIN, 'F' }, { K_MGAUCHE, MOD_WIN | MOD_SHIFT, VK_LEFT }, { K_MDROITE, MOD_WIN | MOD_SHIFT, VK_RIGHT } };
static bool ToucheWindows(HWND h) { auto f = (BOOL(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetTaskmanWindow"); return f && f(h); }
// L'explorateur en coulisse laisse toutes les apps du Store voilées si la touche Windows n'est pas à lui : on la lui cède tant qu'il tourne.
// Pressée seule, elle ouvre quand même le menu de Nacre, par le crochet qui n'existe que tant qu'elle est tenue.
// Une fois l'explorateur reparti, Windows ne l'envoie plus par la voie normale : le crochet reste en service.
void ClavierCeder() {
    if (g_essai || g_cedee) return; g_cedee = g_crochetWin = true; RegEcrire(HKEY_CURRENT_USER, SESSION, L"Crochet", L"1"); if (!g_clav) return; Journal(L"touche Windows %s", ToucheWindows(nullptr) ? L"cédée" : L"gardée");
}
bool ClavierCede() { return g_cedee; }
void ClavierReprendre() { if (!g_cedee) return; g_cedee = false; if (!g_clav) return; ToucheWindows(nullptr); Journal(L"touche Windows %s", ToucheWindows(g_clav) ? L"reprise" : L"perdue"); }
void ClavierDebut(HWND h) {
    RegisterShellHookWindow(h);
    if (g_essai) return; g_clav = h;
    // la touche Windows seule arrive ici, comme pour l'explorateur
    if (!RegLire(HKEY_CURRENT_USER, SESSION, L"Crochet").empty()) g_crochetWin = true;
    if (!g_cedee && !ToucheWindows(h)) Journal(L"touche Windows : refusée (%u)", GetLastError());
    LibererRaccourcis(); int rate = 0; for (auto& k : TOUCHES) if (!RegisterHotKey(h, k.id, k.mod, k.vk)) {
        rate++; Journal(L"raccourci %d refusé", k.id);
        if (k.id >= K_HAUT && k.id <= K_MDROITE) g_fleches = true; if (k.id == K_PROJ || k.id == K_TACHES) g_prises = g_fleches = true;
    }
    // Windows garde Win + flèches pour lui sans rien en faire : on les écoute à côté, sans passer devant les autres apps
    if (!Ecouter(h)) Journal(L"clavier : écoute refusée (%u)", GetLastError());
    for (int i = 1; i <= 9; i++) RegisterHotKey(h, K_CHIFFRE + i, MOD_WIN, '0' + i);
    Journal(L"clavier prêt, %d raccourci(s) refusé(s)", rate);
}
void ClavierRaccourci(int id) {
    switch (id) {
    case K_FICHIERS: Ouvrir(L"explorer.exe"); break;
    case K_DISPO: DispositionsOuvrir(); break; case K_PRESSE: PresseBasculer(); break; case K_EMOJI: EmojisBasculer(); break; case K_IDEE: Outil(L"--reglages suggestions"); break;
    case K_EXEC: MenuBasculer(L">"); break;
    case K_BUREAU: BureauMontrer(); break;
    case K_CHERCHER: MenuBasculer(); break;
    case K_VOLET: VoletBasculer(); break;
    case K_CAL: CalendrierBasculer(); break;
    case K_PARAM: Ouvrir(L"ms-settings:"); break;
    case K_MENU2: MenuAlim(); break;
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
