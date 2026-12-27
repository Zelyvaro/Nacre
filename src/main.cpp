// Nacre : une interface pour Windows. Un seul exe : gardien, interface, installateur, réglages, outils.
#include "pochettes.h"
#include "applis.h"
#include "fonds.h"
#include "ile.h"
#include "pose.h"
#include "habits.h"
void PhotosTaches(const wstring&); void PhotosPetites(const wstring&, const wstring&);
#include <psapi.h>

int OutilPrincipal(const vector<wstring>& a); void PhotosEcrans(const wstring&); void PhotosFichiers(const wstring&, const wstring&); void PhotosDialogue(const wstring&, const wstring&); void PhotosPresse(const wstring&); void PhotoCurseurs(const wstring&); void PhotosReglages(const wstring&);
void PhotosPanneaux(const wstring& d, int); bool PhotoBarre(const wstring&); Surface* MenuSurface(); void ClavierBrut(LPARAM); void EffacerNacre(bool);
HWND g_noyau = nullptr; wstring g_majPrete; static UINT g_hook, g_barres; static int g_code = 0;

// ── Fil de l'interface ──
static std::map<UINT_PTR, Fn> g_tard; static UINT_PTR g_num = 1000;
void Plus_tard(int ms, Fn f) { UINT_PTR n = ++g_num; g_tard[n] = std::move(f); SetTimer(g_noyau, n, ms, nullptr); }
void DansInterface(Fn f) { auto p = new Fn(std::move(f)); if (!PostMessageW(g_noyau, WM_APP + 10, 0, (LPARAM)p)) delete p; }
static bool g_bientot = false;
static void Bientot() { if (g_bientot) return; g_bientot = true; Plus_tard(70, [] { g_bientot = false; FenetresRelire(); HabillageSuivre(); BarresRedessiner(); }); }
static bool g_seul = false;                       // fenêtre à part (dossiers, menus) : ni barre ni bureau
void Relire() { Reglages av = R; R.Lire(); T.Charger(); if (g_seul) { ToutRedessiner(); return; } if (av.theme != R.theme || av.accent != R.accent || av.cadres != R.cadres || av.curseurs != R.curseurs) { IconesOublier(); HabillageRefaire(); } if (av.taille != R.taille || av.autres != R.autres || av.cacher != R.cacher) BarresRefaire(); if (av.dispo != R.dispo) DispositionsArrimage(R.dispo); if (av.fond != R.fond || av.fonds != R.fonds) BureauRefaire(); ToutRedessiner(); BarresRedessiner(); IleRefaire(); if (av.police != R.police || av.sons != R.sons || av.verrou != R.verrou || av.emblemes != R.emblemes || av.cadres != R.cadres || av.accent != R.accent || av.theme != R.theme || av.fond != R.fond) HabitsSuivre(); }
void HabitsSuivre() { static int n = 0; int k = ++n; Plus_tard(1800, [k] { if (k == n && !g_essai) Outil(L"--habits"); }); }

// ── Mises à jour ──
static void MajVoir() { HANDLE h = Lancer(L"--maj"); if (!h) return; std::thread([h] { WaitForSingleObject(h, 600000); CloseHandle(h); wstring v = Utf16(LireFichier(Donnees() + L"\\maj\\prete.txt")); if (!v.empty()) DansInterface([v] { if (g_majPrete == v) return; g_majPrete = v; Avis_(L"Nacre", L"Nacre " + v + L" est disponible", L"Clique pour l'installer.", L"", [] { MajPoser(); }); }); }).detach(); }
void MajPoser() { wstring f = Donnees() + L"\\maj\\Nacre-Setup.exe"; if (!Existe(f) || !JeuEnCours().empty()) return; wstring l = L"\"" + f + L"\" --mise-a-jour"; STARTUPINFOW s{ sizeof s }; PROCESS_INFORMATION p{}; if (CreateProcessW(nullptr, l.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) { CloseHandle(p.hThread); CloseHandle(p.hProcess); } }
void MajDebut() {
    if (g_essai) return; wstring av = RegLire(HKEY_CURRENT_USER, CLE_NACRE, L"Vue"); if (!av.empty() && av != NACRE_VERSION) Plus_tard(2500, [av] { Avis_(L"Nacre", L"Nacre est à jour", av + L" → " + NACRE_VERSION, L"", {}); }); if (!av.empty() && av != NACRE_VERSION && !CoeurLa()) Plus_tard(14000, [] { Avis_(L"Nacre", L"Habiller tout Windows", L"Police et icônes Nacre dans toutes les apps.", L"", [] { Outil(L"--reglages habillage"); }); }); RegEcrire(HKEY_CURRENT_USER, CLE_NACRE, L"Vue", NACRE_VERSION);
    if (R.maj) Plus_tard(120000, MajVoir); SetTimer(g_noyau, 5, 4 * 3600 * 1000, nullptr); SetTimer(g_noyau, 6, 60000, nullptr);
}

static void Horloge() { SYSTEMTIME t; GetLocalTime(&t); SetTimer(g_noyau, 1, R.secondes ? 1005 - t.wMilliseconds : (60 - t.wSecond) * 1000 - t.wMilliseconds + 20, nullptr); }
// Cacher puis montrer une fenêtre l'annonce de nouveau : chacune n'est examinée qu'une fois
static bool DossierNeuf(HWND h) { static vector<HWND> vus; vus.erase(std::remove_if(vus.begin(), vus.end(), [](HWND x) { return !IsWindow(x); }), vus.end()); if (std::find(vus.begin(), vus.end(), h) != vus.end()) return false; vus.push_back(h); return true; }
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == g_hook && g_hook) {
        switch (w) { case HSHELL_TASKMAN: ToucheMenu(GetMessageTime()); break; case HSHELL_APPCOMMAND: CommandeApp(GET_APPCOMMAND_LPARAM(l)); return 1; case HSHELL_FLASH: { extern std::map<HWND, bool> g_clignote; if ((HWND)l != GetForegroundWindow()) g_clignote[(HWND)l] = true; Bientot(); break; } case HSHELL_WINDOWCREATED: { wchar_t c[32] = L""; GetClassNameW((HWND)l, c, 32); if (!g_essai && R.fichiers && !wcscmp(c, L"CabinetWClass") && DossierNeuf((HWND)l)) { ShowWindowAsync((HWND)l, SW_HIDE); Outil(Format(L"--reprendre %llu", (uint64_t)l)); } else if (R.cadres && !g_essai) HabillageSuivre(); Bientot(); break; } case HSHELL_REDRAW: case HSHELL_WINDOWDESTROYED: case HSHELL_WINDOWACTIVATED: case HSHELL_RUDEAPPACTIVATED: case HSHELL_MONITORCHANGED: case HSHELL_WINDOWREPLACED: Bientot(); break; } return 0;
    }
    switch (m) {
    case WM_COPYDATA: { auto d = (COPYDATASTRUCT*)l; if (d->dwData != 0x4E43 || d->cbData < 2 || d->cbData > 65536) return 0; wstring s((const wchar_t*)d->lpData, d->cbData / 2 - 1); DansInterface([s] { Commande(s); }); return 1; }
    case WM_INPUT: ClavierBrut(l); break;
    case WM_CLIPBOARDUPDATE: PresseNoter(); return 0;
    case WM_HOTKEY: ClavierRaccourci((int)w); return 0;
    case WM_TIMER:
        if (w == 1) { Horloge(); BarresRedessiner(); } else if (w == 2) { static size_t n = 0; FenetresRelire(); size_t k = g_fen.size(); for (auto& f : g_fen) k = k * 31 + (size_t)f.h + (size_t)f.mon + f.mini; k = k * 31 + (size_t)g_active; if (k != n) { n = k; BarresRedessiner(); } IleVoir(); } else if (w == 5) { if (R.maj) MajVoir(); } else if (w == 6) { LASTINPUTINFO i{ sizeof i }; GetLastInputInfo(&i); if (R.maj && !g_majPrete.empty() && GetTickCount() - i.dwTime > 240000 && !PleinEcran(Moniteurs()[0].h)) MajPoser(); }
        else { KillTimer(h, w); auto i = g_tard.find(w); if (i != g_tard.end()) { Fn f = std::move(i->second); g_tard.erase(i); f(); } } return 0;
    case WM_APP + 10: { auto f = (Fn*)l; (*f)(); delete f; return 0; }
    case WM_APP + 20: g_code = (int)w; PostQuitMessage(g_code); return 0;
    case WM_APP + 21: Relire(); return 0;
    case WM_DISPLAYCHANGE: { static int j = 0; int k = ++j; Plus_tard(500, [k] { if (k == j) { FermerPanneaux(); BarresRefaire(); BureauRefaire(); IleRefaire(); } }); return 0; }
    case WM_POWERBROADCAST: Bientot(); return TRUE;
    case WM_ENDSESSION: if (w) { R.Ecrire(); ExitProcess(0); } return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void Noyau() { WNDCLASSW c{}; c.lpfnWndProc = Proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"Nacre.Noyau"; RegisterClassW(&c); g_noyau = CreateWindowExW(WS_EX_TOOLWINDOW, L"Nacre.Noyau", g_essai ? L"essai" : L"Nacre", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, nullptr); g_hook = RegisterWindowMessageW(L"SHELLHOOK"); }
// Fenêtre de service des processus à part : minuteries et changements de réglages
void Fil() { if (g_noyau) return; g_seul = true; WNDCLASSW c{}; c.lpfnWndProc = Proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"Nacre.Fil"; RegisterClassW(&c); g_noyau = CreateWindowExW(WS_EX_TOOLWINDOW, L"Nacre.Fil", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, nullptr); }
static int Interface() {
    HANDLE un = CreateMutexW(nullptr, TRUE, g_essai ? L"Nacre.Essai" : L"Nacre.Interface"); if (GetLastError() == ERROR_ALREADY_EXISTS) return SORTIE_WINDOWS; (void)un; Journal(L"Nacre %s : ouverture%s", NACRE_VERSION, g_essai ? L" (essai)" : L""); Noyau();
    if (!g_essai) { MINIMIZEDMETRICS mm{ sizeof mm }; SystemParametersInfoW(SPI_GETMINIMIZEDMETRICS, sizeof mm, &mm, 0); mm.iArrange |= ARW_HIDE; SystemParametersInfoW(SPI_SETMINIMIZEDMETRICS, sizeof mm, &mm, 0); SetProcessShutdownParameters(2, 0); }
    FondsReprendre(); CatalogueLire(); PochettesLire(); FenetresRelire(); ReseauDebut(g_noyau); if (!g_essai || !Env(L"NACRE_BUREAU").empty()) BureauDebut(); BarreDebut(); PlateauDebut(); ClavierDebut(g_noyau); IleDebut(); DispositionsDebut(); Horloge(); SetTimer(g_noyau, 2, 1000, nullptr); AvisDebut(); MajDebut(); HabillageDebut(); HabitsSuivre(); PresseDebut(g_noyau); CatalogueRafraichir();
    if (!g_essai) { for (auto n : { L"ShellDesktopSwitchEvent", L"msgina: ShellReadyEvent", L"Global\\msgina: ShellReadyEvent" }) if (HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, n)) { SetEvent(e); CloseHandle(e); }
        HKEY k; DWORD d = 0; if (!RegCreateKeyExW(HKEY_CURRENT_USER, CLE_NACRE L"\\Session", 0, nullptr, REG_OPTION_VOLATILE, KEY_WRITE, nullptr, &k, &d)) { RegCloseKey(k); if (d == REG_CREATED_NEW_KEY) Plus_tard(600, [] { Outil(L"--demarrages"); }); } }
    Journal(L"interface prête, %d apps, %d écran(s)", (int)g_apps.size(), (int)Moniteurs().size()); wstring dem = Env(L"NACRE_OUVRE"); if (dem == L"menu") Plus_tard(1500, [] { MenuBasculer(); }); if (dem == L"presse" || dem == L"emojis") { auto f = dem == L"presse" ? PresseBasculer : EmojisBasculer; Plus_tard(1500, f); Plus_tard(4500, f); } if (dem == L"volet") Plus_tard(1500, [] { VoletBasculer(Moniteurs()[0].r.right - 220); });
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } Journal(L"fermeture (%d)", (int)m.wParam); if (m.wParam == SORTIE_WINDOWS) HabillageRendre(); return (int)m.wParam;
}

// ── Gardien : le programme que Windows lance à l'ouverture de session ──
static int Garde() {
    HANDLE un = CreateMutexW(nullptr, TRUE, L"Nacre.Garde"); if (GetLastError() == ERROR_ALREADY_EXISTS) return 0; (void)un; if (GetAsyncKeyState(VK_SHIFT) < 0) { Journal(L"Maj enfoncée : Windows pour cette session"); BasculerVersWindows(); return 0; } vector<ULONGLONG> chutes;
    for (;;) {
        HANDLE p = Lancer(L"--interface"); int muet = 0; if (!p) { BasculerVersWindows(); return 1; }
        while (WaitForSingleObject(p, 5000) == WAIT_TIMEOUT) { HWND n = FindWindowW(L"Nacre.Noyau", L"Nacre"); DWORD_PTR r; if (n && !SendMessageTimeoutW(n, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 4000, &r)) { if (++muet >= 4) { Journal(L"interface figée, relance"); TerminateProcess(p, 90); } } else muet = 0; }
        DWORD c = 0; GetExitCodeProcess(p, &c); CloseHandle(p); if (c == SORTIE_WINDOWS || GetSystemMetrics(SM_SHUTTINGDOWN)) return 0; if (c == SORTIE_RELANCE) continue;
        ULONGLONG t = GetTickCount64(); chutes.push_back(t); while (!chutes.empty() && t - chutes.front() > 90000) chutes.erase(chutes.begin()); Journal(L"interface arrêtée (0x%x), %d fois", c, (int)chutes.size());
        if (chutes.size() >= 3) { Journal(L"trop de chutes : Windows reprend la main"); PoserShell(false); BasculerVersWindows(); return 1; } Sleep(400);
    }
}
static LONG WINAPI Chute(EXCEPTION_POINTERS* e) { HMODULE m = nullptr; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)e->ExceptionRecord->ExceptionAddress, &m); wchar_t n[MAX_PATH] = L""; GetModuleFileNameW(m, n, MAX_PATH); Journal(L"CHUTE 0x%08x dans %s +0x%llx", e->ExceptionRecord->ExceptionCode, NomDe(n).c_str(), (BYTE*)e->ExceptionRecord->ExceptionAddress - (BYTE*)m); return EXCEPTION_EXECUTE_HANDLER; }

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    SetUnhandledExceptionFilter(Chute); int n; LPWSTR* v = CommandLineToArgvW(GetCommandLineW(), &n); vector<wstring> a(v + 1, v + n); LocalFree(v); for (size_t i = 0; i < a.size();) if (a[i] == L"--essai") { g_essai = true; a.erase(a.begin() + i); } else if (a[i] == L"--ecran" && i + 1 < a.size()) { g_ecran = _wtoi(a[i + 1].c_str()); a.erase(a.begin() + i, a.begin() + i + 2); } else i++;
    wstring q = a.empty() ? L"" : a[0]; if (q == L"--garde") return Garde(); OleInitialize(nullptr); R.Lire(); if (q == L"--maj") return MajChercher(false); DessinDebut(); int o = OutilPrincipal(a); if (o >= 0) return o;
    if (q == L"--applis") return HoteApplis(); if (q == L"--fiche" && a.size() > 1) { int FicheMontrer(const wstring&); return FicheMontrer(a[1]); }
    if (q == L"--interface") return Interface(); if (q == L"--emojis") return FenetreEmojis(a.size() > 1 ? (HWND)_wcstoui64(a[1].c_str(), nullptr, 10) : nullptr); if (q == L"--habiller" && a.size() > 1) { HWND w = (HWND)_wcstoui64(a[1].c_str(), nullptr, 10); Habiller(w, a.size() < 3); return 0; }
    if (q == L"--demarre" && a.size() > 3) { bool DemarreMettre(bool, const wstring&, const wstring&, bool); return !DemarreMettre(true, a[1], a[3], a[2] == L"1"); }
    if (q == L"--photo-0.2" && a.size() > 2) { g_essai = true; Fil(); CreateDirectoryW(a[1].c_str(), nullptr); PhotoCurseurs(a[1]); PhotosPresse(a[1]); PhotosDialogue(a[1], a.size() > 3 ? a[3] : a[2]); PhotosFichiers(a[1], a[2]); PhotosReglages(a[1]); return 0; }
    if (q == L"--photo-0.5" && a.size() > 1) { g_essai = true; Fil(); CreateDirectoryW(a[1].c_str(), nullptr); wstring n = a.size() > 3 ? a[3] : L"tphr"; auto fait = [&](wchar_t c) { return n.find(c) != wstring::npos; }; if (fait(L't')) PhotosTaches(a[1]); if (fait(L'p')) PhotosPetites(a[1], a.size() > 2 ? a[2] : L""); if (fait(L'h')) PhotosHabits(a[1]); if (fait(L'r')) PhotosReglages(a[1]); if (fait(L'e')) PhotosEcrans(a[1]); return 0; }
    if (q == L"--photo-dispositions" && a.size() > 1) { void PhotosDispositions(const wstring&); g_essai = true; Noyau(); CatalogueLire(); FenetresRelire(); CreateDirectoryW(a[1].c_str(), nullptr); for (auto& f : g_fen) IconeDe(f.cle); ULONGLONG t = GetTickCount64(); while (GetTickCount64() - t < 4000) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(10); } PhotosDispositions(a[1]); return 0; }
    if (q == L"--photo-ile" && a.size() > 1) { void PhotosFonds(const wstring&); g_essai = true; Noyau(); if (!Env(L"NACRE_DATA").empty()) FondsReprendre(); CreateDirectoryW(a[1].c_str(), nullptr); PhotosIle(a[1]); PhotosFonds(a[1]); return 0; }
    if (q == L"--photo-poses" && a.size() > 1) { void PhotosPoses(const wstring&); g_essai = true; Noyau(); CatalogueLire(); PochettesLire(); CreateDirectoryW(a[1].c_str(), nullptr); BureauDebut(); ULONGLONG t = GetTickCount64(); while (GetTickCount64() - t < 5000) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(10); } PhotosPoses(a[1]); return 0; }
    if (q == L"--photo-dossiers" && a.size() > 1) {
        void PhotosPochettes(const wstring&); bool PhotoBureau(const wstring&, int); bool PhotoBarre(const wstring&); g_essai = true; Noyau(); CatalogueLire(); PochettesLire(); FenetresRelire(); CreateDirectoryW(a[1].c_str(), nullptr); auto attendre = [](int ms) { ULONGLONG t = GetTickCount64(); while (GetTickCount64() - t < (ULONGLONG)ms) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(10); } };
        vector<wstring> ids; for (auto& x : g_apps) if (ids.size() < 11) ids.push_back(x.id); if (ids.size() > 10) { R.epingles.assign(ids.begin(), ids.begin() + 3); wstring k = PochetteReunir(L'm', ids[2], { ids[3], ids[4], ids[5], ids[6], ids[7] }); if (auto p = PochetteDe(k)) p->teinte = 5; R.epingles.push_back(ids[8]); R.epingles.push_back(ids[9]); }
        BureauDebut(); BarreDebut(); attendre(6000); PhotoBureau(a[1] + L"\\bureau.png", -1); for (auto& p : g_poch) if (p.lieu == L'b') { p.teinte = (int)(&p - g_poch.data()) % NB_TEINTES; if (&p == &g_poch[0]) { BureauFormat(p.Cle(), true); break; } } BureauRelire(); attendre(500); PhotoBureau(a[1] + L"\\bureau-2.png", (int)g_poch.size() + 1); PhotoBarre(a[1] + L"\\barre.png"); PhotosPochettes(a[1]); MenuBasculer(); attendre(2500); MenuSurface()->Photo(a[1] + L"\\menu.png"); return 0; }
    if (q == L"--photo-glisser" && a.size() > 1) { void PhotosGlisser(const wstring&, const vector<wstring>&); g_essai = true; Noyau(); CatalogueLire(); PochettesLire(); FenetresRelire(); CreateDirectoryW(a[1].c_str(), nullptr); BarreDebut(); PhotosGlisser(a[1], vector<wstring>(a.begin() + 2, a.end())); return 0; }
    if (q == L"--photo-arret" && a.size() > 1) { void PhotosArret(const wstring&); void PhotosTirer(const wstring&); g_essai = true; Noyau(); CatalogueLire(); FenetresRelire(); CreateDirectoryW(a[1].c_str(), nullptr); BureauDebut(); BarreDebut(); ULONGLONG t = GetTickCount64(); while (GetTickCount64() - t < 5000) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(10); } PhotosArret(a[1]); PhotosTirer(a[1]); return 0; }
    if (q == L"--windows") { BasculerVersWindows(); return 0; } if (q == L"--nacre") return !BasculerVersNacre(); if (q == L"--maj-poser") { MajPoser(); return 0; } if (q == L"--reglages") return FenetreReglages(a.size() > 1 ? a[1] : L""); if (q == L"--mise-a-jour") return FenetrePose(1); if (q == L"--retirer") return FenetrePose(2);
    if (q == L"--retirer-tout") { EffacerNacre(true); return 0; }
    if (q == L"--poser") { wstring e = PoserFichiers(); if (!e.empty()) { Journal(L"%s", e.c_str()); return 1; } PoserShell(true); return 0; }
    if (q == L"--photo" && a.size() > 1) { g_essai = true; Noyau(); CatalogueLire(); FenetresRelire(); CreateDirectoryW(a[1].c_str(), nullptr); BarreDebut(); auto attendre = [](int ms) { ULONGLONG t = GetTickCount64(); while (GetTickCount64() - t < (ULONGLONG)ms) { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(10); } }; attendre(2500); MenuBasculer(); attendre(3500); MenuSurface()->Photo(a[1] + L"\\menu.png"); for (wchar_t c : wstring(L"dis")) MenuSurface()->Car(c); attendre(400); MenuSurface()->Photo(a[1] + L"\\recherche.png"); MenuSurface()->Cacher(false); PhotoBarre(a[1] + L"\\barre.png"); PhotosPanneaux(a[1], 0); return PhotosPose(a[1]); }
    if (q == L"--logo" && a.size() > 1) { struct L_ : Surface { void Peindre(Toile& g) override { float t = L(); g.Plein({ t * .04f, t * .04f, t * .96f, t * .96f }, t * .23f, C(0x0C0E13)); g.Halo(t / 2, t / 2, t * .46f, Fondu(T.acc[1], .22f)); g.Symbole(t / 2, t / 2, t * .60f, 1, .35f); g.Contour({ t * .04f, t * .04f, t * .96f, t * .96f }, t * .23f, C(0xE8ECFF, .14f), std::max(1.f, t * .006f)); } } l; for (int s : { 16, 24, 32, 48, 64, 128, 256, 1024 }) { l.Placer(0, 0, s, s); l.Photo(a[1] + Format(L"\\nacre-%d.png", s)); } return 0; }
    return Bas(MonExe()) == Bas(DossierPose() + L"\\Nacre.exe") && EstShell() ? FenetreReglages(L"systeme") : FenetrePose(0);
}
