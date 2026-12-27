// Ce que l'installateur fait à Windows, et comment il le défait.
#include "applis.h"
#include "pose.h"
#include <shlobj.h>
#include <tlhelp32.h>
#include <winhttp.h>
#include <bcrypt.h>

static wstring Cible() { return DossierPose() + L"\\Nacre.exe"; }
bool EstShell() { return Bas(RegLire(HKEY_CURRENT_USER, CLE_LOGON, L"Shell")).find(L"nacre.exe") != wstring::npos; }
static HWND Noyau() { return FindWindowW(L"Nacre.Noyau", nullptr); }
bool EnMarche() { return Noyau() && !FindWindowW(L"Nacre.Noyau", L"essai"); }

// La valeur « Shell » du compte : Windows lance ce programme à la place d'explorer.exe à l'ouverture de session.
// Celle de la machine n'est jamais touchée, les autres comptes et le mode sans échec gardent Windows.
void PoserShell(bool oui) {
    if (oui) {
        wstring a = RegLire(HKEY_CURRENT_USER, CLE_LOGON, L"Shell"); if (!a.empty() && !EstShell()) RegEcrire(HKEY_CURRENT_USER, CLE_NACRE, L"ShellAvant", a);
        wstring c = Cible(); RegEcrire(HKEY_CURRENT_USER, CLE_LOGON, L"Shell", (c.find(L' ') == wstring::npos ? c : L"\"" + c + L"\"") + L" --garde");
    } else if (EstShell()) {
        wstring a = RegLire(HKEY_CURRENT_USER, CLE_NACRE, L"ShellAvant"); if (a.empty()) RegEffacer(HKEY_CURRENT_USER, CLE_LOGON, L"Shell"); else RegEcrire(HKEY_CURRENT_USER, CLE_LOGON, L"Shell", a);
    }
    Journal(L"ouverture de session : %s", EstShell() ? L"Nacre" : L"Windows");
}
static void Raccourci(const wstring& lien, const wstring& args, const wstring& texte) {
    ComPtr<IShellLinkW> l; ComPtr<IPersistFile> f; if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)))) return;
    l->SetPath(Cible().c_str()); l->SetArguments(args.c_str()); l->SetDescription(texte.c_str()); l->SetIconLocation(Cible().c_str(), 0); l.As(&f); f->Save(lien.c_str(), TRUE);
}
static wstring MenuDem() { PWSTR p = nullptr; wstring r; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Programs, 0, nullptr, &p))) r = p; CoTaskMemFree(p); return r + L"\\Nacre.lnk"; }
wstring PoserFichiers() {
    wstring d = DossierPose(), c = Cible(), v = d + Format(L"\\ancien-%u.exe", GetTickCount()); SHCreateDirectoryExW(nullptr, d.c_str(), nullptr);
    if (_wcsicmp(MonExe().c_str(), c.c_str())) {
        WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"\\ancien-*.exe").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do DeleteFileW((d + L"\\" + f.cFileName).c_str()); while (FindNextFileW(h, &f)); FindClose(h); }
        wstring n = c + L".neuf"; if (!CopyFileW(MonExe().c_str(), n.c_str(), FALSE)) return Format(L"Copie impossible (%u)", GetLastError());
        if (Existe(c) && !MoveFileExW(c.c_str(), v.c_str(), MOVEFILE_REPLACE_EXISTING)) return Format(L"Nacre.exe est verrouillé (%u)", GetLastError());
        if (!MoveFileExW(n.c_str(), c.c_str(), MOVEFILE_REPLACE_EXISTING)) { DWORD e = GetLastError(); MoveFileW(v.c_str(), c.c_str()); return Format(L"Mise en place impossible (%u)", e); }
        DeleteFileW((c + L":Zone.Identifier").c_str());
    }
    if (Env(L"NACRE_POSE").empty()) {
        Raccourci(MenuDem(), L"--reglages", L"Nacre"); auto e = [&](const wchar_t* n, const wstring& x) { RegEcrire(HKEY_CURRENT_USER, CLE_RETRAIT, n, x); };
        e(L"DisplayName", L"Nacre"); e(L"DisplayVersion", NACRE_VERSION); e(L"Publisher", L"Zelyvaro"); e(L"DisplayIcon", c); e(L"InstallLocation", d); e(L"UninstallString", L"\"" + c + L"\" --retirer"); RegEcrire(HKEY_CURRENT_USER, CLE_RETRAIT, L"NoModify", 1); RegEcrire(HKEY_CURRENT_USER, CLE_RETRAIT, L"NoRepair", 1); RegEcrire(HKEY_CURRENT_USER, CLE_RETRAIT, L"EstimatedSize", 2048);
    }
    Journal(L"Nacre %s posé dans %s", NACRE_VERSION, d.c_str()); return L"";
}
static void Processus(std::initializer_list<const wchar_t*> noms, std::function<void(DWORD)> f) { DWORD moi; ProcessIdToSessionId(GetCurrentProcessId(), &moi); HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W p{ sizeof p }; vector<DWORD> v; for (BOOL ok = Process32FirstW(s, &p); ok; ok = Process32NextW(s, &p)) for (auto n : noms) if (!_wcsicmp(p.szExeFile, n)) { DWORD se = ~0u; ProcessIdToSessionId(p.th32ProcessID, &se); if (se == moi) v.push_back(p.th32ProcessID); } CloseHandle(s); for (auto i : v) f(i); }
static void Finir(DWORD pid) { if (HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid)) { TerminateProcess(h, 0); CloseHandle(h); } }
// ShellHost (panneau rapide de Windows) garde Win + A et Win + P. sihost le relance aussitôt : le raccourci se prend dans l'intervalle.
void LibererRaccourcis() { Processus({ L"ShellHost.exe" }, [](DWORD pid) { if (HANDLE h = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid)) { TerminateProcess(h, 0); WaitForSingleObject(h, 1000); CloseHandle(h); } }); }
// la clé de Nacre d'abord : créée par la ligne suivante, elle serait volatile et refuserait les réglages durables
static void SessionOuverte() { RegEcrire(HKEY_CURRENT_USER, CLE_NACRE, L"Version", NACRE_VERSION); HKEY k; if (!RegCreateKeyExW(HKEY_CURRENT_USER, CLE_NACRE L"\\Session", 0, nullptr, REG_OPTION_VOLATILE, KEY_WRITE, nullptr, &k, nullptr)) RegCloseKey(k); }

bool BasculerVersNacre() {
    if (EnMarche()) return true;
    Processus({ L"Parure.exe" }, Finir);                                 // deux barres se gêneraient
    if (HWND t = FindWindowW(L"Shell_TrayWnd", nullptr)) {
        DWORD pid; GetWindowThreadProcessId(t, &pid); HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, pid); PostMessageW(t, WM_USER + 436, 0, 0);     // « Quitter l'explorateur », sa sortie normale
        bool fini = h && WaitForSingleObject(h, 5000) == WAIT_OBJECT_0;
        if (!fini && h && !FindWindowW(L"OperationStatusWindow", nullptr)) {   // sourd à la demande : fermeture ferme, sauf copie en cours
            Journal(L"bascule : l'explorateur ne répond pas, fermeture ferme"); TerminateProcess(h, 0); fini = WaitForSingleObject(h, 3000) == WAIT_OBJECT_0; Sleep(1200);
            if (EnMarche()) { CloseHandle(h); return true; }                  // Windows a déjà relancé l'interface inscrite, donc Nacre
        }
        if (h) CloseHandle(h);
        if (!fini) { Journal(L"bascule : l'explorateur ne s'est pas fermé"); return false; }
    }
    Processus({ L"StartMenuExperienceHost.exe", L"SearchHost.exe", L"ShellExperienceHost.exe", L"Widgets.exe", L"WidgetBoard.exe" }, Finir); SessionOuverte();
    wstring l = L"\"" + Cible() + L"\" --garde"; STARTUPINFOW s{ sizeof s }; PROCESS_INFORMATION p{}; if (!CreateProcessW(nullptr, l.data(), nullptr, nullptr, FALSE, CREATE_BREAKAWAY_FROM_JOB, nullptr, nullptr, &s, &p) && !CreateProcessW(nullptr, l.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) { ShellExecuteW(nullptr, nullptr, L"explorer.exe", nullptr, nullptr, SW_SHOWNORMAL); return false; }
    CloseHandle(p.hThread); CloseHandle(p.hProcess); for (int i = 0; i < 100 && !EnMarche(); i++) Sleep(100); return EnMarche();
}
bool ArreterInterface(int code) { HWND n = Noyau(); if (!n) return true; DWORD pid; GetWindowThreadProcessId(n, &pid); HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, pid); PostMessageW(n, WM_APP + 20, code, 0); bool ok = h && WaitForSingleObject(h, 6000) == WAIT_OBJECT_0; if (h) CloseHandle(h); return ok; }
// L'explorateur lance les démarrages du compte une fois par session, et le retient ici : Nacre l'a déjà fait pour lui
static void DemarragesFaits() { DWORD s = 0; ProcessIdToSessionId(GetCurrentProcessId(), &s); HKEY k; if (!RegCreateKeyExW(HKEY_CURRENT_USER, Format(L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\SessionInfo\\%u\\StartupHasBeenRun", s).c_str(), 0, nullptr, REG_OPTION_VOLATILE, KEY_WRITE, nullptr, &k, nullptr)) RegCloseKey(k); }
HANDLE ExplorateurLancer(std::function<void(DWORD)> pendant) {
    DemarragesFaits(); wstring av; if (EstShell()) { av = RegLire(HKEY_CURRENT_USER, CLE_LOGON, L"Shell"); RegEffacer(HKEY_CURRENT_USER, CLE_LOGON, L"Shell"); }
    wchar_t w[MAX_PATH]; GetWindowsDirectoryW(w, MAX_PATH); wstring l = wstring(w) + L"\\explorer.exe"; STARTUPINFOW s{ sizeof s }; PROCESS_INFORMATION p{}; bool ok = CreateProcessW(l.c_str(), nullptr, nullptr, nullptr, FALSE, CREATE_BREAKAWAY_FROM_JOB, nullptr, w, &s, &p) || CreateProcessW(l.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, w, &s, &p);
    if (ok) { CloseHandle(p.hThread); pendant(p.dwProcessId); } if (!av.empty()) RegEcrire(HKEY_CURRENT_USER, CLE_LOGON, L"Shell", av); return ok ? p.hProcess : nullptr;
}
void ExplorateurQuitter(HANDLE p, DWORD pid) {
    for (HWND h = nullptr; (h = FindWindowExW(nullptr, h, L"Shell_TrayWnd", nullptr));) { DWORD q; GetWindowThreadProcessId(h, &q); if (q == pid) { PostMessageW(h, WM_USER + 436, 0, 0); break; } }
    if (WaitForSingleObject(p, 5000) != WAIT_OBJECT_0) { TerminateProcess(p, 0); WaitForSingleObject(p, 2000); } Processus({ L"StartMenuExperienceHost.exe", L"SearchHost.exe", L"ShellExperienceHost.exe", L"Widgets.exe", L"WidgetBoard.exe" }, Finir);
}
void HabillageRendre(); int HabitsRendre(); bool CoeurLa(); bool CoeurDemander(bool, HWND);
void BasculerVersWindows() {
    // Lancé alors que Nacre est inscrit comme shell, explorer.exe n'ouvrirait qu'un dossier : on retire d'abord l'inscription.
    bool remettre = false; wstring av; if (EstShell()) { av = RegLire(HKEY_CURRENT_USER, CLE_LOGON, L"Shell"); remettre = true; RegEffacer(HKEY_CURRENT_USER, CLE_LOGON, L"Shell"); } ArreterInterface(SORTIE_WINDOWS); ApplisFin(); HabillageRendre(); HabitsRendre(); LibererRaccourcis(); DemarragesFaits(); Sleep(300);
    wchar_t w[MAX_PATH]; GetWindowsDirectoryW(w, MAX_PATH); wstring l = wstring(w) + L"\\explorer.exe"; STARTUPINFOW s{ sizeof s }; PROCESS_INFORMATION p{}; if (CreateProcessW(l.c_str(), nullptr, nullptr, nullptr, FALSE, CREATE_BREAKAWAY_FROM_JOB, nullptr, nullptr, &s, &p) || CreateProcessW(l.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) { CloseHandle(p.hThread); CloseHandle(p.hProcess); }
    for (int i = 0; i < 100 && !FindWindowW(L"Shell_TrayWnd", nullptr); i++) Sleep(100); Sleep(1500); if (remettre) RegEcrire(HKEY_CURRENT_USER, CLE_LOGON, L"Shell", av);
    // Parure a été fermé à la bascule : l'explorateur ne relance rien en cours de session, on le fait pour lui
    wstring pa = RegLire(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Parure"); bool la = false; Processus({ L"Parure.exe" }, [&](DWORD) { la = true; });
    if (!pa.empty() && !la) { STARTUPINFOW s2{ sizeof s2 }; PROCESS_INFORMATION p2{}; if (CreateProcessW(nullptr, pa.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s2, &p2)) { CloseHandle(p2.hThread); CloseHandle(p2.hProcess); } }
}
void EffacerNacre(bool donnees) {
    PoserShell(false); if (EnMarche()) BasculerVersWindows(); HabillageRendre(); HabitsRendre(); if (CoeurLa()) CoeurDemander(false, nullptr); PoserShell(false); Processus({ L"Nacre.exe" }, [](DWORD p) { if (p != GetCurrentProcessId() && Bas(CheminDuProcessus(p)) == Bas(Cible())) Finir(p); }); DeleteFileW(MenuDem().c_str()); RegDeleteTreeW(HKEY_CURRENT_USER, CLE_RETRAIT); RegDeleteTreeW(HKEY_CURRENT_USER, CLE_NACRE);
    // l'exe en cours ne peut pas s'effacer lui-même : cmd le fait juste après
    wstring c = L"cmd.exe /d /c ping -n 4 127.0.0.1 >nul & rd /s /q \"" + DossierPose() + L"\""; if (donnees) c += L" & rd /s /q \"" + Donnees() + L"\""; wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); STARTUPINFOW s{ sizeof s }; PROCESS_INFORMATION p{}; if (CreateProcessW(nullptr, c.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, t, &s, &p)) { CloseHandle(p.hThread); CloseHandle(p.hProcess); }
}

// ── Mises à jour : la dernière release GitHub, vérifiée par son empreinte ──
static bool Telecharger(const wstring& url, std::string& o, size_t max) {
    URL_COMPONENTS u{ sizeof u }; wchar_t h[256], p[2048]; u.lpszHostName = h; u.dwHostNameLength = 256; u.lpszUrlPath = p; u.dwUrlPathLength = 2048; if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS) return false; bool ok = false;
    HINTERNET s = WinHttpOpen(L"Nacre", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0), c = WinHttpConnect(s, h, u.nPort, 0), r = WinHttpOpenRequest(c, L"GET", p, nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE); DWORD st = 0, n = sizeof st;
    if (r && WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr) && WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &st, &n, nullptr) && st == 200) { ok = true; char b[16384]; DWORD l; while (ok && WinHttpReadData(r, b, sizeof b, &l) && l) { o.append(b, l); if (o.size() > max) ok = false; } }
    WinHttpCloseHandle(r); WinHttpCloseHandle(c); WinHttpCloseHandle(s); return ok;
}
static std::string Sha(const std::string& d) { BCRYPT_ALG_HANDLE a; BYTE h[32]{}; if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0)) return ""; BCryptHash(a, nullptr, 0, (PUCHAR)d.data(), (ULONG)d.size(), h, 32); BCryptCloseAlgorithmProvider(a, 0); std::string r; char b[3]; for (auto x : h) { sprintf_s(b, "%02x", x); r += b; } return r; }
static std::string Champ(const std::string& j, const std::string& c, size_t de) { size_t p = j.find("\"" + c + "\"", de); if (p == std::string::npos) return ""; p = j.find('"', j.find(':', p) + 1); size_t f = j.find('"', p + 1); return f == std::string::npos ? "" : j.substr(p + 1, f - p - 1); }
int MajChercher(bool) {
    std::string j, d; wstring dos = Donnees() + L"\\maj"; CreateDirectoryW(dos.c_str(), nullptr); if (!Telecharger(L"https://api.github.com/repos/Zelyvaro/Nacre/releases/latest", j, 4 << 20)) return 2;
    wstring v = Utf16(Champ(j, "tag_name", 0)); if (v.size() < 2 || v[0] != L'v') return 2; v.erase(0, 1); int a[3]{}, b[3]{}; swscanf_s(v.c_str(), L"%d.%d.%d", a, a + 1, a + 2); swscanf_s(NACRE_VERSION, L"%d.%d.%d", b, b + 1, b + 2); if (std::lexicographical_compare(b, b + 3, a, a + 3) == false) { DeleteFileW((dos + L"\\prete.txt").c_str()); return 1; }
    wstring f = dos + L"\\Nacre-Setup.exe"; size_t p = j.find("\"Nacre-Setup.exe\""); if (p == std::string::npos) return 2; std::string e = Champ(j, "digest", p), u = Champ(j, "browser_download_url", p); if (e.size() != 71 || e.compare(0, 7, "sha256:") || u.compare(0, 53, "https://github.com/Zelyvaro/Nacre/releases/download/v")) return 2; e.erase(0, 7);
    if (Sha(LireFichier(f)) != e) { if (!Telecharger(Utf16(u), d, 64 << 20) || Sha(d) != e) { Journal(L"mise à jour %s : téléchargement refusé (empreinte)", v.c_str()); return 2; } if (!EcrireFichier(f, d)) return 2; } EcrireFichier(dos + L"\\prete.txt", Utf8(v)); Journal(L"mise à jour %s prête", v.c_str()); return 0;
}
// ── Suggestions : 0 envoyée, 1 pas de réseau, 2 trop d'envois, 3 refusée. Rien d'autre ne part que ce qui est écrit et la version. ──
int IdeeEnvoyer(const wstring& genre, const wstring& texte, const wstring& nom) {
    if (g_essai && Env(L"NACRE_IDEE").empty()) return 3; auto js = [](const wstring& s) { std::string o = "\""; for (char c : Utf8(s)) { if (c == '"' || c == '\\') { o += '\\'; o += c; } else if (c == '\n') o += "\\n"; else if ((BYTE)c >= 32) o += c; else o += ' '; } return o + "\""; };
    std::string d = "{\"genre\":" + js(genre) + ",\"texte\":" + js(texte) + ",\"nom\":" + js(nom) + ",\"version\":" + js(NACRE_VERSION) + "}"; HINTERNET s = WinHttpOpen(L"Nacre", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0); WinHttpSetTimeouts(s, 8000, 8000, 12000, 15000); HINTERNET c = WinHttpConnect(s, L"nacre-relais.fortdex-relay.workers.dev", 443, 0), r = WinHttpOpenRequest(c, L"POST", L"/idee", nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE);
    DWORD st = 0, n = sizeof st; if (r && WinHttpSendRequest(r, L"Content-Type: application/json; charset=utf-8", (DWORD)-1, d.data(), (DWORD)d.size(), (DWORD)d.size(), 0) && WinHttpReceiveResponse(r, nullptr)) WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &st, &n, nullptr); WinHttpCloseHandle(r); WinHttpCloseHandle(c); WinHttpCloseHandle(s); if (st != 200) Journal(L"suggestion : %u", st); return st == 200 ? 0 : !st ? 1 : st == 429 ? 2 : 3;
}
