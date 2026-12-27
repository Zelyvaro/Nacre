#include "base.h"
#include <cstdarg>
#include <tlhelp32.h>

Reglages R;
bool g_essai = false;
int g_ecran = -1;

// ── Texte ──
wstring Bas(wstring s) { if (!s.empty()) CharLowerBuffW(s.data(), (DWORD)s.size()); return s; }

wstring SansAccent(const wstring& s) {
    if (s.empty()) return s;
    int n = NormalizeString(NormalizationD, s.c_str(), (int)s.size(), nullptr, 0);
    if (n <= 0) return Bas(s);
    wstring d(n, 0);
    n = NormalizeString(NormalizationD, s.c_str(), (int)s.size(), d.data(), n);
    if (n <= 0) return Bas(s);
    d.resize(n);
    wstring r;
    for (wchar_t c : d) if (c < 0x300 || c > 0x36F) r += c;
    return Bas(r);
}

std::string Utf8(const wstring& s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string r(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), r.data(), n, nullptr, nullptr);
    return r;
}
wstring Utf16(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    wstring r(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), r.data(), n);
    return r;
}
vector<wstring> Couper(const wstring& s, wchar_t c) {
    vector<wstring> r; size_t a = 0;
    while (a <= s.size()) {
        size_t b = s.find(c, a);
        if (b == wstring::npos) b = s.size();
        r.push_back(s.substr(a, b - a));
        a = b + 1;
    }
    return r;
}
wstring Format(const wchar_t* f, ...) {
    wchar_t b[2048]; va_list a; va_start(a, f);
    _vsnwprintf_s(b, _TRUNCATE, f, a); va_end(a);
    return b;
}
wstring NomDe(const wstring& c) { size_t p = c.find_last_of(L"\\/"); return p == wstring::npos ? c : c.substr(p + 1); }
wstring DossierDe(const wstring& c) { size_t p = c.find_last_of(L"\\/"); return p == wstring::npos ? L"" : c.substr(0, p); }
bool Existe(const wstring& c) { return GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; }

std::string LireFichier(const wstring& c) {
    std::string r;
    HANDLE h = CreateFileW(c.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return r;
    LARGE_INTEGER t{}; GetFileSizeEx(h, &t);
    if (t.QuadPart < 64 * 1024 * 1024) {
        r.resize((size_t)t.QuadPart); DWORD n = 0;
        if (!ReadFile(h, r.data(), (DWORD)r.size(), &n, nullptr)) n = 0;
        r.resize(n);
    }
    CloseHandle(h);
    return r;
}
// Écrit à côté puis remplace : une coupure de courant ne laisse jamais un fichier à moitié écrit.
bool EcrireFichier(const wstring& c, const std::string& s) {
    wstring t = c + L".tmp";
    HANDLE h = CreateFileW(t.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0; BOOL ok = WriteFile(h, s.data(), (DWORD)s.size(), &n, nullptr) && n == s.size();
    CloseHandle(h);
    return ok && MoveFileExW(t.c_str(), c.c_str(), MOVEFILE_REPLACE_EXISTING);
}
uint64_t Empreinte(const wstring& s) {
    uint64_t h = 1469598103934665603ull;
    for (wchar_t c : s) { h ^= c; h *= 1099511628211ull; }
    return h;
}
wstring Env(const wchar_t* n) {
    wchar_t b[1024]; DWORD l = GetEnvironmentVariableW(n, b, 1024);
    return l && l < 1024 ? wstring(b, l) : wstring();
}

// ── Lieux ──
wstring Donnees() {
    static wstring d = [] {
        wstring x = Env(L"NACRE_DATA");
        if (x.empty()) x = Env(L"LOCALAPPDATA") + L"\\Nacre";
        CreateDirectoryW(x.c_str(), nullptr);
        CreateDirectoryW((x + L"\\icones").c_str(), nullptr);
        CreateDirectoryW((x + L"\\fonds").c_str(), nullptr);
        return x;
    }();
    return d;
}
wstring MonExe() { static wchar_t b[1024]; if (!b[0]) GetModuleFileNameW(nullptr, b, 1024); return b; }
wstring DossierPose() {
    wstring x = Env(L"NACRE_POSE");
    return x.empty() ? Env(L"LOCALAPPDATA") + L"\\Programs\\Nacre" : x;
}

void Journal(const wchar_t* f, ...) {
    static std::mutex m; std::lock_guard<std::mutex> v(m);
    wchar_t b[1024]; va_list a; va_start(a, f); _vsnwprintf_s(b, _TRUNCATE, f, a); va_end(a);
    SYSTEMTIME t; GetLocalTime(&t);
    std::string l = Utf8(Format(L"%04d-%02d-%02d %02d:%02d:%02d  %s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, b));
    wstring c = Donnees() + L"\\journal.txt";
    WIN32_FILE_ATTRIBUTE_DATA i;
    if (GetFileAttributesExW(c.c_str(), GetFileExInfoStandard, &i) && i.nFileSizeLow > 512 * 1024)
        MoveFileExW(c.c_str(), (c + L".old").c_str(), MOVEFILE_REPLACE_EXISTING);
    HANDLE h = CreateFileW(c.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD n; WriteFile(h, l.data(), (DWORD)l.size(), &n, nullptr); CloseHandle(h);
}

// ── Registre ──
wstring RegLire(HKEY r, const wchar_t* c, const wchar_t* n, const wchar_t* d) {
    wchar_t b[2048]; DWORD t = sizeof b;
    return RegGetValueW(r, c, n, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, b, &t) == ERROR_SUCCESS ? wstring(b) : wstring(d);
}
DWORD RegNombre(HKEY r, const wchar_t* c, const wchar_t* n, DWORD d) {
    DWORD v = 0, t = sizeof v;
    return RegGetValueW(r, c, n, RRF_RT_REG_DWORD, nullptr, &v, &t) == ERROR_SUCCESS ? v : d;
}
bool RegEcrire(HKEY r, const wchar_t* c, const wchar_t* n, const wstring& v) {
    return RegSetKeyValueW(r, c, n, REG_SZ, v.c_str(), (DWORD)(v.size() + 1) * 2) == ERROR_SUCCESS;
}
bool RegEcrire(HKEY r, const wchar_t* c, const wchar_t* n, DWORD v) {
    return RegSetKeyValueW(r, c, n, REG_DWORD, &v, sizeof v) == ERROR_SUCCESS;
}
void RegEffacer(HKEY r, const wchar_t* c, const wchar_t* n) { RegDeleteKeyValueW(r, c, n); }

// ── Processus ──
HANDLE Lancer(const wstring& args, bool cache) {
    wstring l = L"\"" + MonExe() + L"\" " + args;
    if (g_essai) l += L" --essai";
    STARTUPINFOW s{ sizeof s }; PROCESS_INFORMATION p{};
    if (cache) { s.dwFlags = STARTF_USESHOWWINDOW; s.wShowWindow = SW_HIDE; }
    if (!CreateProcessW(nullptr, l.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) return nullptr;
    AllowSetForegroundWindow(p.dwProcessId);
    CloseHandle(p.hThread);
    return p.hProcess;
}
void Outil(const wstring& args) { if (HANDLE h = Lancer(args)) CloseHandle(h); }

// L'ouverture passe par un processus à part : les extensions tierces du shell n'entrent jamais dans l'interface.
void Ouvrir(const wstring& cible, const wstring& args) {
    Outil(L"--ouvrir \"" + cible + L"\"" + (args.empty() ? L"" : L" --args " + args));
}

wstring CheminDuProcessus(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return L"";
    wchar_t b[1024]; DWORD n = 1024;
    BOOL ok = QueryFullProcessImageNameW(h, 0, b, &n);
    CloseHandle(h);
    return ok ? wstring(b, n) : L"";
}

// ── Jeu en cours (même logique que Parure et ZelyTooth) ──
static const wchar_t* biblio[] = { L"\\steamapps\\common\\", L"\\epic games\\", L"\\xboxgames\\", L"\\riot games\\", L"\\ea games\\", L"\\rockstar games\\", L"\\gog galaxy\\games\\" };
static const wchar_t* sauf[] = { L"\\launcher\\", L"\\steamworks shared\\", L"\\wallpaper_engine\\", L"\\social club\\", L"\\riot client\\", L"\\ue_" };
bool CheminDeJeu(const wstring& x) { if (x.find(L"\\fivem") != wstring::npos) return true; for (auto s : sauf) if (x.find(s) != wstring::npos) return false; for (auto b : biblio) if (x.find(b) != wstring::npos) return true; return false; }
static const wchar_t* connus[] = { L"eurotrucks2.exe", L"amtrucks.exe", L"fortniteclient-win64-shipping.exe", L"rocketleague.exe", L"gta5.exe",
        L"gta5_enhanced.exe", L"playgtav.exe", L"fivem.exe", L"rdr2.exe", L"cs2.exe", L"valorant-win64-shipping.exe", L"league of legends.exe",
        L"r5apex.exe", L"r5apex_dx12.exe", L"cod.exe" };
static bool Connu(const wstring& nom) { for (auto c : connus) if (nom == c) return true; return nom.rfind(L"fivem_", 0) == 0; }
bool ExeDeJeu(const wstring& chemin) { wstring c = Bas(chemin); return Connu(c.substr(c.find_last_of(L'\\') + 1)) || CheminDeJeu(c); }
wstring JeuEnCours() {
    QUERY_USER_NOTIFICATION_STATE q;
    if (SUCCEEDED(SHQueryUserNotificationState(&q)) && q == QUNS_RUNNING_D3D_FULL_SCREEN) return L"un jeu";
    wstring r;
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE) return r;
    PROCESSENTRY32W p{ sizeof p };
    for (BOOL ok = Process32FirstW(s, &p); ok && r.empty(); ok = Process32NextW(s, &p)) {
        wstring n = Bas(p.szExeFile);
        for (auto c : connus) if (n == c) r = p.szExeFile;
        if (n.rfind(L"fivem_", 0) == 0) r = L"FiveM";
    }
    CloseHandle(s);
    if (!r.empty()) return r;
    struct Etat { wstring* r; } e{ &r };
    EnumWindows([](HWND h, LPARAM l) -> BOOL {
        RECT c;
        if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER) || !GetWindowRect(h, &c) || c.right - c.left < 320) return TRUE;
        DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
        wstring x = Bas(CheminDuProcessus(pid));
        for (auto s : sauf) if (x.find(s) != wstring::npos) return TRUE;
        for (auto b : biblio) if (x.find(b) != wstring::npos) { *((Etat*)l)->r = NomDe(x); return FALSE; }
        return TRUE;
    }, (LPARAM)&e);
    return r;
}

// ── Réglages ──
void Reglages::Lire() {
    Reglages d; d.epingles.clear();
    wstring s = Utf16(LireFichier(Donnees() + L"\\reglages.ini"));
    for (auto& l : Couper(s, L'\n')) {
        size_t p = l.find(L'=');
        if (p == wstring::npos) continue;
        wstring k = l.substr(0, p), v = l.substr(p + 1);
        while (!v.empty() && (v.back() == L'\r' || v.back() == L' ')) v.pop_back();
        bool b = v == L"1";
        if (k == L"theme") d.theme = v; else if (k == L"accent") d.accent = v;
        else if (k == L"taille") d.taille = std::clamp(_wtoi(v.c_str()), 40, 64);
        else if (k == L"cacher") d.cacher = b; else if (k == L"autres") d.autres = v;
        else if (k == L"fond") d.fond = v; else if (k == L"icones") d.icones = b;
        else if (k == L"secondes") d.secondes = b; else if (k == L"avis") d.avis = b;
        else if (k == L"maj") d.maj = b; else if (k == L"cadres") d.cadres = b; else if (k == L"curseurs") d.curseurs = b; else if (k == L"fichiers") d.fichiers = b; else if (k == L"presse") d.presse = b; else if (k == L"options") d.options = b; else if (k == L"dispo") d.dispo = b; else if (k == L"ile") d.ile = b; else if (k == L"police") d.police = b; else if (k == L"sons") d.sons = b; else if (k == L"verrou") d.verrou = b; else if (k == L"emblemes") d.emblemes = b; else if (k == L"outils") d.outils = b; else if (k == L"ilejeu") d.ileJeu = b; else if (k == L"fondecran") { size_t q = v.find(L'|'); if (q != wstring::npos) d.fonds[v.substr(0, q)] = v.substr(q + 1); } else if (k == L"epingle" && !v.empty()) d.epingles.push_back(v);
    }
    *this = d;
}
void Reglages::Ecrire() const {
    wstring s = L"theme=" + theme + L"\naccent=" + accent + Format(L"\ntaille=%d\ncacher=%d\n", taille, cacher)
        + L"autres=" + autres + L"\nfond=" + fond + Format(L"\nicones=%d\nsecondes=%d\navis=%d\nmaj=%d\n", icones, secondes, avis, maj);
    s += Format(L"cadres=%d\ncurseurs=%d\nfichiers=%d\npresse=%d\n", cadres, curseurs, fichiers, presse);
    s += Format(L"ile=%d\nilejeu=%d\ndispo=%d\noptions=%d\n", ile, ileJeu, dispo, options) + Format(L"police=%d\nsons=%d\nverrou=%d\nemblemes=%d\noutils=%d\n", police, sons, verrou, emblemes, outils); for (auto& f : fonds) s += L"fondecran=" + f.first + L"|" + f.second + L"\n";
    for (auto& e : epingles) s += L"epingle=" + e + L"\n";
    EcrireFichier(Donnees() + L"\\reglages.ini", Utf8(s));
}
