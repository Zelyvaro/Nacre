// L'explorateur de fichiers de Nacre. Chaque fenêtre est un processus à elle : la fermer rend toute sa mémoire.
#include "interface.h"
#include "dialogue.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <propsys.h>
#include <propkey.h>
#include <propvarutil.h>
#include <condition_variable>
#include <deque>
#include <set>
#include <atomic>
HRESULT DonneesDe(const vector<PIDLIST_ABSOLUTE>& v, IDataObject** d);      // bureau.cpp

struct Element { wstring nom, chemin, ext, origine; uint64_t taille = 0; FILETIME date{}; DWORD attr = 0; bool dossier = false, sel = false; };
struct Onglet { wstring chemin; vector<wstring> avant, apres; float defile = 0; };
struct Lecture { int gen; vector<Element> v; DWORD err = 0; uint64_t libre = 0, total = 0; bool suite = false, fin = true; };
struct Vignette { wstring cle; vector<uint32_t> px; int w = 0, h = 0; };

static wstring Connu(REFKNOWNFOLDERID id) { PWSTR p = nullptr; wstring r; if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) r = p; CoTaskMemFree(p); return r; }
wstring TailleTexte(uint64_t t) { if (t < 1024) return Format(L"%llu o", t); const wchar_t* u[] = { L"Ko", L"Mo", L"Go", L"To" }; double d = (double)t / 1024; int i = 0; while (d >= 1000 && i < 3) { d /= 1024; i++; } wstring s = Format(d < 10 && i ? L"%.1f %s" : L"%.0f %s", d, u[i]); std::replace(s.begin(), s.end(), L'.', L','); return s; }
wstring DateTexte(FILETIME f) {
    if (!f.dwHighDateTime) return L""; FILETIME l; SYSTEMTIME s, n; FileTimeToLocalFileTime(&f, &l); FileTimeToSystemTime(&l, &s); GetLocalTime(&n); FILETIME a, b; SYSTEMTIME js = s, jn = n; js.wHour = js.wMinute = js.wSecond = js.wMilliseconds = jn.wHour = jn.wMinute = jn.wSecond = jn.wMilliseconds = 0; SystemTimeToFileTime(&js, &a); SystemTimeToFileTime(&jn, &b);
    long long j = ((long long)(((uint64_t)b.dwHighDateTime << 32 | b.dwLowDateTime) - ((uint64_t)a.dwHighDateTime << 32 | a.dwLowDateTime))) / 864000000000LL; if (j == 0) return Format(L"Aujourd'hui %02d:%02d", s.wHour, s.wMinute); if (j == 1) return Format(L"Hier %02d:%02d", s.wHour, s.wMinute);
    static const wchar_t* m[] = { L"janv.", L"févr.", L"mars", L"avr.", L"mai", L"juin", L"juil.", L"août", L"sept.", L"oct.", L"nov.", L"déc." }; return Format(L"%d %s %d", s.wDay, m[(s.wMonth + 11) % 12], s.wYear);
}
wstring TypeDe(const wstring& e, bool dossier) {
    if (dossier) return L"Dossier"; if (e.empty()) return L"Fichier"; static const std::map<wstring, const wchar_t*> t = { { L"txt", L"Texte" }, { L"lnk", L"Raccourci" }, { L"url", L"Lien web" }, { L"exe", L"Application" }, { L"msi", L"Installateur" }, { L"zip", L"Archive ZIP" }, { L"rar", L"Archive RAR" }, { L"7z", L"Archive 7z" }, { L"pdf", L"Document PDF" }, { L"docx", L"Document Word" }, { L"xlsx", L"Classeur Excel" }, { L"bat", L"Script" }, { L"cmd", L"Script" }, { L"ps1", L"Script PowerShell" }, { L"dll", L"Bibliothèque" }, { L"ini", L"Configuration" } };
    auto i = t.find(e); if (i != t.end()) return i->second; wstring m; for (auto c : e) m += (wchar_t)towupper(c); for (auto x : { L"jpg", L"jpeg", L"png", L"gif", L"webp", L"bmp", L"svg", L"heic", L"tif" }) if (e == x) return L"Image " + m; for (auto x : { L"mp4", L"mkv", L"mov", L"avi", L"webm" }) if (e == x) return L"Vidéo " + m; for (auto x : { L"mp3", L"wav", L"flac", L"ogg", L"m4a" }) if (e == x) return L"Audio " + m; return L"Fichier " + m;
}
static wstring ExtDe(const wstring& n) { size_t p = n.rfind(L'.'); return p == wstring::npos || !p ? L"" : Bas(n.substr(p + 1)); }
static bool Parmi(const wstring& e, const wchar_t* l) { return !e.empty() && wcsstr(l, (L" " + e + L" ").c_str()); }
static bool ALaVignette(const wstring& e) { return Parmi(e, L" jpg jpeg png gif webp bmp heic tif tiff avif mp4 mkv mov avi webm wmv pdf psd "); }
static bool VraieIcone(const wstring& e) { return Parmi(e, L" exe lnk url ico msi scr appref-ms "); }
static wstring NomCourant(const wstring& c) {
    if (c == L"pc") return L"Ce PC"; if (c == L"corbeille") return L"Corbeille"; if (c.size() <= 3 && c.size() > 1 && c[1] == L':') { wchar_t n[128] = L""; GetVolumeInformationW((c.substr(0, 2) + L"\\").c_str(), n, 128, nullptr, nullptr, nullptr, nullptr, 0); return (n[0] ? wstring(n) : L"Disque") + L" (" + c.substr(0, 2) + L")"; }
    static const std::pair<wstring, const wchar_t*> k[] = { { Connu(FOLDERID_Desktop), L"Bureau" }, { Connu(FOLDERID_Downloads), L"Téléchargements" }, { Connu(FOLDERID_Documents), L"Documents" }, { Connu(FOLDERID_Pictures), L"Images" }, { Connu(FOLDERID_Videos), L"Vidéos" }, { Connu(FOLDERID_Music), L"Musique" } };
    for (auto& x : k) if (!_wcsicmp(x.first.c_str(), c.c_str())) return x.second; return NomDe(c);
}
static const char* Embleme(const wstring& c) { wstring n = NomCourant(c); if (n == L"Bureau") return "ecran"; if (n == L"Téléchargements") return "maj"; if (n == L"Documents") return "document"; if (n == L"Images") return "image"; if (n == L"Vidéos") return "video"; if (n == L"Musique") return "musique"; return nullptr; }
const char* EmblemeDossier(const wstring& c) { return Embleme(c); }

// ── Lecture d'un dossier ──
static void LireDossier(const wstring& d, bool caches, vector<Element>& v, DWORD& err) {
    WIN32_FIND_DATAW f; wstring b = d; if (b.back() != L'\\') b += L'\\'; HANDLE h = FindFirstFileExW((b + L"*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH); if (h == INVALID_HANDLE_VALUE) { err = GetLastError(); return; }
    do {
        if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..") || (!caches && (f.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)))) continue; Element e; e.nom = f.cFileName; e.chemin = b + e.nom; e.dossier = f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY; e.attr = f.dwFileAttributes;
        if (!e.dossier) { e.ext = ExtDe(e.nom); e.taille = (uint64_t)f.nFileSizeHigh << 32 | f.nFileSizeLow; if (e.ext == L"lnk" || e.ext == L"url") e.nom.resize(e.nom.size() - 4); } e.date = f.ftLastWriteTime; v.push_back(std::move(e));
    } while (FindNextFileW(h, &f)); FindClose(h);
}
static wstring MonSid() { HANDLE t; wstring r; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return r; BYTE b[256]; DWORD n; if (GetTokenInformation(t, TokenUser, b, sizeof b, &n)) { PSID s = ((TOKEN_USER*)b)->User.Sid; r = Format(L"S-%d-%d", SID_REVISION, GetSidIdentifierAuthority(s)->Value[5]); for (int i = 0; i < *GetSidSubAuthorityCount(s); i++) r += Format(L"-%u", *GetSidSubAuthority(s, i)); } CloseHandle(t); return r; }
static void LireCorbeille(vector<Element>& v) {   // chaque élément jeté a un fichier $I qui garde son nom et sa place d'avant
    wstring sid = MonSid(); DWORD m = GetLogicalDrives(); for (int i = 0; i < 26; i++) if (m >> i & 1) {
        wstring r = Format(L"%c:\\", L'A' + i); if (GetDriveTypeW(r.c_str()) != DRIVE_FIXED) continue; r += L"$Recycle.Bin\\" + sid; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((r + L"\\$I*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue;
        do { std::string d = LireFichier(r + L"\\" + f.cFileName); if (d.size() < 28) continue; auto p = (const BYTE*)d.data(); Element e; uint64_t ver = *(uint64_t*)p; e.taille = *(uint64_t*)(p + 8); e.date = *(FILETIME*)(p + 16); size_t deb = ver == 2 ? 28 : 24, n = (d.size() - deb) / 2; e.origine.assign((const wchar_t*)(p + deb), n); e.origine = e.origine.c_str(); wstring nom = f.cFileName; nom[1] = L'R'; e.chemin = r + L"\\" + nom; if (!Existe(e.chemin)) continue; e.nom = NomDe(e.origine); e.ext = ExtDe(e.nom); e.attr = GetFileAttributesW(e.chemin.c_str()); e.dossier = e.attr & FILE_ATTRIBUTE_DIRECTORY; if (e.dossier) e.ext.clear(); v.push_back(e); } while (FindNextFileW(h, &f)); FindClose(h);
    }
}

// ── Vignettes et icônes d'applications, dans un fil à part ──
static struct { std::mutex m; std::condition_variable cv; std::deque<std::pair<wstring, int>> q; bool la = false; } g_file;
static void Vignettes(HWND h) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;) {
        std::pair<wstring, int> d; { std::unique_lock<std::mutex> l(g_file.m); g_file.cv.wait(l, [] { return !g_file.q.empty(); }); d = g_file.q.back(); g_file.q.pop_back(); }
        auto v = new Vignette{ d.first }; wstring c = d.first; bool grand = c[0] == L'!'; if (grand) c.erase(0, 1); ComPtr<IShellItemImageFactory> f; HBITMAP b = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(c.c_str(), nullptr, IID_PPV_ARGS(&f)))) { bool ic = VraieIcone(ExtDe(c)); if (SUCCEEDED(f->GetImage({ d.second, d.second }, ic ? SIIGBF_ICONONLY : grand ? SIIGBF_RESIZETOFIT : SIIGBF_THUMBNAILONLY, &b)) && b) { PixelsDe(b, v->px, v->w, v->h); DeleteObject(b); } }
        PostMessageW(h, WM_APP + 52, 0, (LPARAM)v);
    }
}

// ── La fenêtre ──
struct Fichiers : Surface {
    vector<Onglet> on; int io = 0; vector<Element> tous; vector<int> vus; int gen = 0, cur = -1, ancre = -1, vise = -1, foyer = 0, renomme = -1, cible = -1, tri = 0; bool grille = false, sens = true, caches = false, charge = false, tire = false, fige = false, presse = false, rect = false, chercheTout = false;
    float cote = 210, but = 0, reste = 0; POINT pa{}; float ra = 0, rb = 0, rc = 0, rd = 0; wstring choisir, message; uint64_t libre = 0, total = 0; Champ adresse, cherche, renom; Rf zl{}; std::unordered_map<wstring, ComPtr<ID2D1Bitmap>> vign; std::set<wstring> dem; vector<wstring> favoris; std::atomic<int> veille{ 0 }; HANDLE arret = nullptr;
    wstring frappe; double frappeT = 0; wstring oeil; bool gauche = false; ComPtr<IDataObject> moi;
    Fichiers() { cadre = true; minL = 660; minH = 420; }
    Onglet& O() { return on[io]; } const wchar_t* Nom() override { return L"Fichiers"; }
    bool Special() { return O().chemin == L"pc"; } bool Poubelle() { return O().chemin == L"corbeille"; }

    // ── Préférences ──
    static wstring Ini() { return Donnees() + L"\\fichiers.ini"; }
    int LG = 1160, HT = 740;
    void Prefs() { for (auto& l : Couper(Utf16(LireFichier(Ini())), L'\n')) { size_t p = l.find(L'='); if (p == wstring::npos) continue; wstring k = l.substr(0, p), v = l.substr(p + 1); int n = _wtoi(v.c_str()); if (k == L"grille") grille = n; else if (k == L"tri") tri = std::clamp(n, 0, 3); else if (k == L"sens") sens = n; else if (k == L"caches") caches = n; else if (k == L"l") LG = std::clamp(n, 660, 3000); else if (k == L"h") HT = std::clamp(n, 420, 2000); else if (k == L"favori") favoris.push_back(v); } }
    void Garder() { if (!h) return; WINDOWPLACEMENT w{ sizeof w }; GetWindowPlacement(h, &w); if (!IsIconic(h)) { LG = (int)((w.rcNormalPosition.right - w.rcNormalPosition.left) / ech); HT = (int)((w.rcNormalPosition.bottom - w.rcNormalPosition.top) / ech); } wstring s = Format(L"grille=%d\ntri=%d\nsens=%d\ncaches=%d\nl=%d\nh=%d\n", grille, tri, sens, caches, LG, HT); for (auto& f : favoris) s += L"favori=" + f + L"\n"; EcrireFichier(Ini(), Utf8(s)); }

    // ── Navigation ──
    void Titre() { if (h) SetWindowTextW(h, (NomCourant(O().chemin)).c_str()); }
    double tourT = -9; void Actualiser() { tourT = Maintenant(); Charger(true); Redessiner(); }
    void Charger(bool garder = false) {
        int g = ++gen; wstring c = O().chemin; bool ca = caches; charge = true; message.clear(); if (!garder) { for (auto& e : tous) e.sel = false; cur = ancre = vise = -1; renomme = -1; if (foyer == 3) foyer = 0; }
        auto f = [this, g, c, ca] { auto l = new Lecture{ g }; if (c == L"corbeille") LireCorbeille(l->v); else if (c != L"pc") { LireDossier(c, ca, l->v, l->err); ULARGE_INTEGER a{}, b{}; GetDiskFreeSpaceExW(c.c_str(), &a, &b, nullptr); l->libre = a.QuadPart; l->total = b.QuadPart; } return l; };
        if (!h) Recevoir(f()); else { std::thread([f, h = h] { if (auto l = f()) PostMessageW(h, WM_APP + 50, 0, (LPARAM)l); }).detach(); if (!garder) Surveiller(); } Titre(); Redessiner();
    }
    void Aller(wstring c, bool histoire = true) {
        if (c != L"pc" && c != L"corbeille") { wchar_t x[2048]; ExpandEnvironmentStringsW(c.c_str(), x, 2048); c = x; while (c.size() > 3 && c.back() == L'\\') c.pop_back(); if (c.size() == 2 && c[1] == L':') c += L'\\'; DWORD a = GetFileAttributesW(c.c_str()); if (a == INVALID_FILE_ATTRIBUTES) { Question(h, "info", L"Introuvable", c, { L"OK" }); return; } if (!(a & FILE_ATTRIBUTE_DIRECTORY)) { ::Ouvrir(c); return; } }
        if (histoire && !O().chemin.empty() && O().chemin != c) { O().avant.push_back(O().chemin); O().apres.clear(); } O().chemin = c; O().defile = but = 0; cherche.Mettre(L""); chercheTout = false; foyer = 0; oeil.clear(); if (vign.size() > 300) { vign.clear(); dem.clear(); } tous.clear(); vus.clear(); Charger();
    }
    void Reculer() { if (O().avant.empty()) return; wstring c = O().avant.back(); O().avant.pop_back(); O().apres.push_back(O().chemin); choisir = O().chemin; Aller(c, false); }
    void Avancer() { if (O().apres.empty()) return; wstring c = O().apres.back(); O().apres.pop_back(); O().avant.push_back(O().chemin); Aller(c, false); }
    void Monter() { wstring c = O().chemin; if (Special()) return; if (Poubelle() || c.size() <= 3) { Aller(L"pc"); return; } choisir = c; wstring d = DossierDe(c); if (d.size() == 2) d += L'\\'; if (d.size() < 3 || d == L"\\") d = L"pc"; Aller(d); }
    void NouvelOnglet(const wstring& c) { O().defile = but; on.push_back({}); io = (int)on.size() - 1; Aller(c); }
    void Changer(int i) { if (i == io || i < 0 || i >= (int)on.size()) return; O().defile = but; io = i; but = O().defile; cherche.Mettre(L""); tous.clear(); vus.clear(); Charger(); }
    void FermerOnglet(int i) { if (on.size() == 1) { PostMessageW(h, WM_CLOSE, 0, 0); return; } on.erase(on.begin() + i); if (io >= (int)on.size() || io > i) io--; but = O().defile; tous.clear(); vus.clear(); Charger(); }
    void Surveiller() {
        if (arret) { SetEvent(arret); arret = nullptr; } wstring c = O().chemin; if (Special() || Poubelle()) return; HANDLE a = arret = CreateEventW(nullptr, TRUE, FALSE, nullptr); HWND w = h;
        std::thread([a, c, w] { HANDLE n = FindFirstChangeNotificationW(c.c_str(), FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE); if (n != INVALID_HANDLE_VALUE) { HANDLE t[] = { a, n }; while (WaitForMultipleObjects(2, t, FALSE, INFINITE) == WAIT_OBJECT_0 + 1) { PostMessageW(w, WM_APP + 51, 0, 0); if (WaitForSingleObject(a, 300) == WAIT_OBJECT_0) break; FindNextChangeNotification(n); } FindCloseChangeNotification(n); } CloseHandle(a); }).detach();
    }
    void Recevoir(Lecture* l) {
        std::unique_ptr<Lecture> p(l); if (l->gen != gen) return;
        if (l->suite) { for (auto& e : l->v) tous.push_back(std::move(e)); if (l->fin) charge = false; Trier(); Redessiner(); return; }
        std::set<wstring> s; for (auto& e : tous) if (e.sel) s.insert(e.chemin); wstring c = cur >= 0 && cur < (int)vus.size() ? tous[vus[cur]].chemin : L""; if (!choisir.empty()) { s = { choisir }; c = choisir; } tous = std::move(l->v); libre = l->libre; total = l->total; charge = false;
        if (l->err && l->err != ERROR_FILE_NOT_FOUND) message = l->err == ERROR_ACCESS_DENIED ? L"Accès refusé" : L"Dossier illisible"; for (auto& e : tous) e.sel = s.count(e.chemin) > 0; Trier(); cur = -1; for (int i = 0; i < (int)vus.size(); i++) if (tous[vus[i]].chemin == c) cur = ancre = i; if (!choisir.empty()) { choisir.clear(); if (cur >= 0) Montrer_(cur); } but = std::clamp(but, 0.f, Max()); Redessiner();
    }
    void Trier() {
        std::set<wstring> s; vus.clear(); wstring f = chercheTout ? L"" : SansAccent(cherche.t); for (int i = 0; i < (int)tous.size(); i++) if (f.empty() || SansAccent(tous[i].nom).find(f) != wstring::npos) vus.push_back(i); else tous[i].sel = false;
        std::sort(vus.begin(), vus.end(), [this](int a, int b) { auto &x = tous[a], &y = tous[b]; if (x.dossier != y.dossier) return x.dossier; int c = tri == 1 ? CompareFileTime(&x.date, &y.date) : tri == 2 ? x.ext.compare(y.ext) : tri == 3 ? (x.taille < y.taille ? -1 : x.taille > y.taille) : 0; if (!c) { c = StrCmpLogicalW(x.nom.c_str(), y.nom.c_str()); if (tri) return c < 0; } return sens ? c < 0 : c > 0; });
    }
    void TriPar(int t) { if (tri == t) sens = !sens; else { tri = t; sens = t == 0 || t == 2; } Trier(); Garder(); Redessiner(); }
    void ChercherTout() {                         // dans tous les sous-dossiers
        wstring q = SansAccent(cherche.t), d = O().chemin; if (q.empty() || Special() || Poubelle()) return; chercheTout = true; int g = ++gen; tous.clear(); vus.clear(); but = 0; charge = true; bool ca = caches; HWND w = h; auto pg = &gen;
        std::thread([=] {
            std::deque<wstring> f{ d }; int n = 0; ULONGLONG t = GetTickCount64(); auto l = new Lecture{ g }; l->suite = true; l->fin = false;
            while (!f.empty() && n < 3000 && *pg == g) { wstring c = f.front(); f.pop_front(); vector<Element> v; DWORD e = 0; LireDossier(c, ca, v, e); for (auto& x : v) { if (x.dossier && !(x.attr & FILE_ATTRIBUTE_REPARSE_POINT)) f.push_back(x.chemin); if (SansAccent(x.nom).find(q) != wstring::npos) { x.origine = c; l->v.push_back(std::move(x)); n++; } } if (l->v.size() && GetTickCount64() - t > 250) { t = GetTickCount64(); PostMessageW(w, WM_APP + 50, 0, (LPARAM)l); l = new Lecture{ g }; l->suite = true; l->fin = false; } }
            l->fin = true; PostMessageW(w, WM_APP + 50, 0, (LPARAM)l);
        }).detach(); foyer = 0; Redessiner();
    }

    // ── Géométrie de la liste ──
    static constexpr float LI = 36, GL = 118, GH = 126;
    int Col() const { return std::max(1, (int)((zl.right - zl.left - 20) / GL)); }
    Rf Case(int i) const { if (!grille) return Boite(zl.left + 8, zl.top + 4 + i * LI, zl.right - zl.left - 20, LI); int c = Col(); float w = (zl.right - zl.left - 20) / c; return Boite(zl.left + 8 + (i % c) * w, zl.top + 8 + (i / c) * GH, w, GH); }
    float Haut() const { return grille ? 16 + ((vus.size() + Col() - 1) / Col()) * GH : 8 + vus.size() * LI; }
    float Max() const { return std::max(0.f, Haut() - (zl.bottom - zl.top)); }
    int Dessous(float x, float y) const { if (y < zl.top || y > zl.bottom || x < zl.left || x > zl.right - 12) return -1; float q = y + reste; if (!grille) { int i = (int)((q - zl.top - 4) / LI); if (q < zl.top + 4 || i >= (int)vus.size()) return -1; return i; } int c = Col(); for (int l = std::max(0, (int)((q - zl.top - 8) / GH)), i = l * c; i < (l + 1) * c && i < (int)vus.size(); i++) { Rf r = Case(i); if (x >= r.left + 5 && x < r.right - 5 && q >= r.top + 2 && q < r.bottom - 2) return i; } return -1; }
    void Montrer_(int i) { if (zl.bottom <= zl.top) return; Rf r = Case(i); if (r.top - but < zl.top + 4) but = r.top - zl.top - 4; if (r.bottom - but > zl.bottom - 4) but = r.bottom - zl.bottom + 4; but = std::clamp(but, 0.f, Max()); }

    // ── Sélection et actions ──
    vector<Element*> Choix() { vector<Element*> v; for (int i : vus) if (tous[i].sel) v.push_back(&tous[i]); return v; }
    void Rien() { for (auto& e : tous) e.sel = false; }
    void Seul(int i) { Rien(); if (i >= 0 && i < (int)vus.size()) tous[vus[i]].sel = true; cur = ancre = i; }
    void Jusque(int i) { if (ancre < 0) ancre = 0; Rien(); for (int k = std::min(ancre, i); k <= std::max(ancre, i); k++) tous[vus[k]].sel = true; cur = i; }
    wstring Liste() { wstring s; for (auto e : Choix()) s += e->chemin + L"\n"; wstring f = Donnees() + Format(L"\\liste-%u-%llu.txt", GetCurrentProcessId(), GetTickCount64()); EcrireFichier(f, Utf8(s)); return L"\"" + f + L"\""; }
    void OuvrirUn(Element& e, bool onglet = false) {
        if (Poubelle()) { Restaurer(); return; } wstring c = e.chemin; if (e.dossier) { if (onglet) NouvelOnglet(c); else Aller(c); return; }
        if (e.ext == L"lnk") { ComPtr<IShellLinkW> l; ComPtr<IPersistFile> f; wchar_t b[MAX_PATH] = L""; if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) && SUCCEEDED(l.As(&f)) && SUCCEEDED(f->Load(c.c_str(), STGM_READ)) && SUCCEEDED(l->GetPath(b, MAX_PATH, nullptr, 0)) && b[0] && (GetFileAttributesW(b) & (FILE_ATTRIBUTE_DIRECTORY | 0x80000000)) == FILE_ATTRIBUTE_DIRECTORY) { if (onglet) NouvelOnglet(b); else Aller(b); return; } }
        if (e.ext == L"zip") { wchar_t p[128] = L""; DWORD n = 128; AssocQueryStringW(ASSOCF_NONE, ASSOCSTR_PROGID, L".zip", nullptr, p, &n); if (!p[0] || !_wcsicmp(p, L"CompressedFolder")) { Extraire(); return; } } ::Ouvrir(c);
    }
    void OuvrirChoix() { auto v = Choix(); if (v.size() == 1) { OuvrirUn(*v[0]); return; } vector<wstring> d; for (auto e : v) if (!e->dossier) ::Ouvrir(e->chemin); else d.push_back(e->chemin); for (auto& x : d) NouvelOnglet(x); }
    static wstring Libre(const wstring& d, const wstring& n, const wstring& x = L"") { wstring b = d; if (b.back() != L'\\') b += L'\\'; wstring c = b + n + x; for (int i = 2; Existe(c); i++) c = b + n + Format(L" %d", i) + x; return c; }
    bool Ecrivable() { return !Special() && !Poubelle(); }
    void NouveauDossier() { if (!Ecrivable()) return; wstring c = Libre(O().chemin, L"Nouveau dossier"); if (!CreateDirectoryW(c.c_str(), nullptr)) { Question(h, "info", L"Création impossible", L"Windows refuse d'écrire dans ce dossier.", { L"OK" }); return; } choisir = c; foyer = 30; Charger(true); }
    void NouveauTexte() { if (!Ecrivable()) return; wstring c = Libre(O().chemin, L"Nouveau texte", L".txt"); if (EcrireFichier(c, "")) { choisir = c; foyer = 30; Charger(true); } }
    void Renommer() { if (cur < 0 || cur >= (int)vus.size() || Poubelle()) return; Seul(cur); auto& e = tous[vus[cur]]; renomme = cur; foyer = 3; wstring n = NomDe(e.chemin); renom.Mettre(n); if (!e.dossier) { size_t p = n.rfind(L'.'); if (p != wstring::npos && p) renom.b = (int)p; } Montrer_(cur); Redessiner(); }
    void Valider() {
        if (renomme < 0) return; int i = renomme; renomme = -1; foyer = 0; Redessiner(); if (i >= (int)vus.size()) return; auto& e = tous[vus[i]]; wstring n = renom.t; while (!n.empty() && (n.back() == L' ' || n.back() == L'.')) n.pop_back(); if (n.empty() || n == NomDe(e.chemin)) return; for (auto c : n) if (wcschr(L"\\/:*?\"<>|", c)) { Question(h, "info", L"Nom refusé", L"Un nom ne peut pas contenir \\ / : * ? \" < > |", { L"OK" }); return; }
        wstring d = DossierDe(e.chemin) + L"\\" + n; if (!MoveFileW(e.chemin.c_str(), d.c_str())) { DWORD er = GetLastError(); Question(h, "info", L"Impossible de renommer", er == ERROR_ALREADY_EXISTS || er == ERROR_FILE_EXISTS ? L"Ce nom existe déjà ici." : er == ERROR_SHARING_VIOLATION ? L"Le fichier est ouvert dans une app." : L"Windows refuse ce changement.", { L"OK" }); return; } choisir = d; Charger(true);
    }
    void Copier(bool couper) { vector<wstring> v; for (auto e : Choix()) v.push_back(e->chemin); if (!v.empty()) CopierFichiers(v, couper); Redessiner(); }
    void Coller() {
        if (!Ecrivable()) return; bool dep = false; auto v = FichiersCopies(dep); if (!v.empty()) { Deposer(v, O().chemin, dep); if (dep && OpenClipboard(h)) { EmptyClipboard(); CloseClipboard(); } return; }
        if (OpenClipboard(h)) { vector<uint32_t> px; int w = 0, ht = 0; if (HANDLE b = GetClipboardData(CF_BITMAP)) PixelsDe((HBITMAP)b, px, w, ht); CloseClipboard(); if (w) { wstring c = Libre(O().chemin, L"Image collée", L".png"); if (EcrirePng(c, px.data(), w, ht, w * 4)) { choisir = c; Charger(true); } } }
    }
    void Deposer(const vector<wstring>& v, const wstring& dest, bool deplacer) { wstring s; for (auto& f : v) s += f + L"\n"; wstring f = Donnees() + Format(L"\\liste-%u-%llu.txt", GetCurrentProcessId(), GetTickCount64()); EcrireFichier(f, Utf8(s)); if (dest == L"corbeille") Outil(L"--jeter \"" + f + L"\""); else Outil(wstring(L"--deposer ") + (deplacer ? L"deplacer" : L"copier") + L" \"" + f + L"\" \"" + dest + (dest.back() == L'\\' ? L"\\\"" : L"\"")); }
    void Jeter(bool vraiment) {
        auto v = Choix(); if (v.empty()) return; if (Poubelle()) vraiment = true;
        if (vraiment) { wstring q = v.size() == 1 ? L"« " + v[0]->nom + L" » ne pourra pas être récupéré." : Format(L"%d éléments ne pourront pas être récupérés.", (int)v.size()); if (Question(h, "corbeille", L"Supprimer définitivement ?", q, { L"Supprimer", L"Annuler" }, true) != 0) return; }
        if (Poubelle()) for (auto e : v) { wstring i = e->chemin; size_t p = i.rfind(L"\\$R"); if (p != wstring::npos) i[p + 2] = L'I'; DeleteFileW(i.c_str()); } Outil((vraiment ? L"--effacer " : L"--jeter ") + Liste()); if (Poubelle()) SetTimer(h, 9, 700, nullptr);
    }
    void Restaurer() { for (auto e : Choix()) { wstring d = e->origine; SHCreateDirectoryExW(nullptr, DossierDe(d).c_str(), nullptr); if (Existe(d)) { size_t p = e->dossier ? wstring::npos : NomDe(d).rfind(L'.'); wstring n = NomDe(d); d = Libre(DossierDe(d), n.substr(0, p), p == wstring::npos ? L"" : n.substr(p)); } if (MoveFileExW(e->chemin.c_str(), d.c_str(), MOVEFILE_COPY_ALLOWED)) { wstring i = e->chemin; size_t p = i.rfind(L"\\$R"); i[p + 2] = L'I'; DeleteFileW(i.c_str()); } else Question(h, "info", L"Restauration impossible", e->nom, { L"OK" }); } Charger(true); }
    void Vider() { if (tous.empty() || Question(h, "corbeille", L"Vider la corbeille ?", Format(L"%d éléments ne pourront pas être récupérés.", (int)tous.size()), { L"Vider", L"Annuler" }, true) != 0) return; SHEmptyRecycleBinW(h, nullptr, SHERB_NOCONFIRMATION | SHERB_NOPROGRESSUI | SHERB_NOSOUND); Charger(); }
    void Extraire() { auto v = Choix(); for (auto e : v) { wstring n = NomDe(e->chemin); wstring d = Libre(DossierDe(e->chemin), n.substr(0, n.rfind(L'.'))); HANDLE p = Lancer(L"--extraire \"" + e->chemin + L"\" \"" + d + L"\""); choisir = d; if (p) CloseHandle(p); } }
    void Compresser() { auto v = Choix(); if (v.empty()) return; wstring n = v.size() == 1 ? NomDe(v[0]->chemin) : NomCourant(O().chemin); if (v.size() == 1 && !v[0]->dossier) n = n.substr(0, n.rfind(L'.')); wstring d = Libre(O().chemin, n, L".zip"); Outil(L"--compresser " + Liste() + L" \"" + d + L"\""); choisir = d; }
    void Tout() { for (int i : vus) tous[i].sel = true; Redessiner(); }

    // ── Menus ──
    void Menu(int i, POINT p) {
        ClientToScreen(h, &p); vector<Entree> e; bool un = Choix().size() == 1; auto sep = [&] { e.push_back({ nullptr, L"", {} }); }; bool ecr = Ecrivable();
        if (i < 0) {
            if (Poubelle()) { e.push_back({ "corbeille", L"Vider la corbeille", [this] { Vider(); }, true, L"", tous.empty() }); } else {
                bool d; bool col = !FichiersCopies(d).empty() || IsClipboardFormatAvailable(CF_BITMAP); e.push_back({ "dossier", L"Nouveau dossier", [this] { NouveauDossier(); }, false, L"Ctrl Maj N" }); e.push_back({ "document", L"Nouveau texte", [this] { NouveauTexte(); } }); e.push_back({ "coller", L"Coller", [this] { Coller(); }, false, L"Ctrl V", !col }); sep(); }
            e.push_back({ "trier", L"Trier par", {}, false, L"", false, false, {}, [this] { return MenuTri(); } }); e.push_back({ caches ? "verif" : "info", L"Fichiers cachés", [this] { caches = !caches; Garder(); Charger(true); }, false, L"Ctrl H", false, caches }); e.push_back({ "actualiser", L"Actualiser", [this] { Actualiser(); }, false, L"F5" });
            if (ecr) { sep(); e.push_back({ "terminal", L"Terminal ici", [this] { ::Ouvrir(L"wt.exe", L"-d \"" + O().chemin + L"\\.\""); } }); e.push_back({ "info", L"Propriétés", [this] { Outil(L"--proprietes \"" + O().chemin + (O().chemin.back() == L'\\' ? L"\\\"" : L"\"")); } }); }
        } else if (Poubelle()) { e.push_back({ "retour", L"Restaurer", [this] { Restaurer(); } }); e.push_back({ "corbeille", L"Supprimer définitivement", [this] { Jeter(true); }, true, L"Suppr" }); }
        else {
            if (R.options) { Outil(L"--menu " + Liste() + Format(L" %d %d %llu", p.x, p.y, (uint64_t)h)); return; } auto& x = tous[vus[i]]; bool dos = x.dossier; wstring c = x.chemin; e.push_back({ dos ? "dossier" : "sortie", L"Ouvrir", [this] { OuvrirChoix(); }, false, L"Entrée" });
            if (dos && un) { e.push_back({ "plus", L"Nouvel onglet", [this, c] { NouvelOnglet(c); } }); bool fa = std::find(favoris.begin(), favoris.end(), c) != favoris.end(); e.push_back({ "epingle", fa ? L"Détacher du côté" : L"Épingler sur le côté", [this, c, fa] { if (fa) favoris.erase(std::find(favoris.begin(), favoris.end(), c)); else favoris.push_back(c); Garder(); Redessiner(); } }); }
            if (un && Parmi(x.ext, L" exe msi bat cmd lnk ")) e.push_back({ "cadenas", L"Ouvrir en administrateur", [c] { Outil(L"--admin \"" + c + L"\""); } }); if (un && Parmi(x.ext, L" zip 7z rar tar gz ")) e.push_back({ "zip", L"Extraire ici", [this] { Extraire(); } });
            sep(); e.push_back({ "couper", L"Couper", [this] { Copier(true); }, false, L"Ctrl X" }); e.push_back({ "copier", L"Copier", [this] { Copier(false); }, false, L"Ctrl C" }); if (un) e.push_back({ "crayon", L"Renommer", [this] { Renommer(); }, false, L"F2" }); e.push_back({ "corbeille", L"Supprimer", [this] { Jeter(false); }, true, L"Suppr" });
            sep(); e.push_back({ "lien", L"Copier le chemin", [this] { wstring s; for (auto q : Choix()) s += (s.empty() ? L"" : L"\r\n") + q->chemin; CopierTexte(s); } }); e.push_back({ "zip", L"Compresser", [this] { Compresser(); } }); e.push_back({ "grille", L"Plus d'options", [this, p] { Outil(L"--menu " + Liste() + Format(L" %d %d %llu", p.x, p.y, (uint64_t)h)); } }); if (un) e.push_back({ "info", L"Propriétés", [c] { Outil(L"--proprietes \"" + c + L"\""); }, false, L"Alt Entrée" });
        }
        MenuPetit(p.x, p.y, e);
    }
    vector<Entree> MenuTri() { const wchar_t* n[] = { L"Nom", L"Date", L"Type", L"Taille" }; vector<Entree> v; for (int i = 0; i < 4; i++) v.push_back({ nullptr, n[i], [this, i] { TriPar(i); }, false, tri == i ? (sens ? L"↑" : L"↓") : L"", false, tri == i }); return v; }

    // ── Clavier ──
    bool Raccourci(UINT k) override { if (k == VK_LEFT || k == VK_BROWSER_BACK) Reculer(); else if (k == VK_RIGHT || k == VK_BROWSER_FORWARD) Avancer(); else if (k == VK_UP) Monter(); else if (k == VK_RETURN) { auto v = Choix(); if (v.size() == 1) Outil(L"--proprietes \"" + v[0]->chemin + L"\""); } else return false; return true; }
    void Adresse() { adresse.Mettre(Special() || Poubelle() ? L"" : O().chemin); foyer = 1; Redessiner(); }
    void Touche(UINT k) override {
        bool ctrl = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0, maj = GetKeyState(VK_SHIFT) < 0; int n = (int)vus.size();
        if (!oeil.empty() && (k == VK_ESCAPE || k == VK_SPACE)) { oeil.clear(); Redessiner(); return; }
        if (ctrl) { if (k == 'T') { NouvelOnglet(O().chemin); return; } if (k == 'R') { Actualiser(); return; } if (k == 'W') { FermerOnglet(io); return; } if (k == 'N' && !maj) { Outil(L"--fichiers"); return; } if (k == 'N') { NouveauDossier(); return; } if (k == VK_TAB) { Changer((io + (maj ? (int)on.size() - 1 : 1)) % (int)on.size()); return; } if (k == 'L') { Adresse(); return; } if (k == 'F' || k == 'E') { foyer = 2; cherche.a = 0; cherche.b = (int)cherche.t.size(); Redessiner(); return; } if (k == 'H') { caches = !caches; Garder(); Charger(true); return; } }
        if (foyer == 3) { if (k == VK_RETURN) Valider(); else if (k == VK_ESCAPE) { renomme = -1; foyer = 0; } else renom.Touche(k); Redessiner(); return; }
        if (foyer == 1) { if (k == VK_RETURN) { wstring a = adresse.t; foyer = 0; if (!a.empty()) Aller(a); } else if (k == VK_ESCAPE) foyer = 0; else adresse.Touche(k); Redessiner(); return; }
        if (foyer == 2) { if (k == VK_ESCAPE) { cherche.Mettre(L""); foyer = 0; if (chercheTout) { chercheTout = false; Charger(); } else Trier(); } else if (k == VK_RETURN) { ChercherTout(); return; } else if (k == VK_DOWN) { foyer = 0; if (n) Seul(0); } else if (cherche.Touche(k)) { if (chercheTout) { chercheTout = false; Charger(); } but = 0; Trier(); } Redessiner(); return; }
        if (ctrl) { if (k == 'A') Tout(); else if (k == 'C') Copier(false); else if (k == 'X') Copier(true); else if (k == 'V') Coller(); return; }
        switch (k) {
        case VK_RETURN: OuvrirChoix(); break; case VK_BACK: Reculer(); break; case VK_F2: Renommer(); break; case VK_F5: Actualiser(); break; case VK_F4: Adresse(); break; case VK_DELETE: Jeter(maj); break; case VK_ESCAPE: if (!cherche.t.empty()) { cherche.Mettre(L""); chercheTout = false; Charger(); } else Rien(); break;
        case VK_APPS: { Rf r = cur >= 0 ? Case(cur) : zl; POINT p{ (int)((r.left + 60) * ech), (int)((r.top - reste + 20) * ech) }; Menu(cur >= 0 && !Choix().empty() ? cur : -1, p); break; }
        case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT: { if (!n) break; if (!grille && (k == VK_LEFT || k == VK_RIGHT)) break; int c = grille ? Col() : 1, pg = std::max(1, (int)((zl.bottom - zl.top) / (grille ? GH : LI)) - 1) * c, i = cur < 0 ? 0 : cur + (k == VK_UP ? -c : k == VK_DOWN ? c : k == VK_LEFT ? -1 : k == VK_RIGHT ? 1 : k == VK_PRIOR ? -pg : k == VK_NEXT ? pg : 0); if (k == VK_HOME) i = 0; if (k == VK_END) i = n - 1; if (i < 0 || i >= n) i = k == VK_PRIOR ? 0 : k == VK_NEXT ? n - 1 : std::clamp(cur, 0, n - 1); if (maj) Jusque(i); else Seul(i); Montrer_(i); if (!oeil.empty()) Oeil(); break; }
        } Redessiner();
    }
    void Oeil() { if (cur < 0 || cur >= (int)vus.size()) return; oeil = tous[vus[cur]].chemin; Demander(L"!" + oeil, 1024); }
    void Car(wchar_t c) override {
        if (foyer == 1) adresse.Car(c); else if (foyer == 3) renom.Car(c); else if (foyer == 2) { if (cherche.Car(c)) { if (chercheTout) { chercheTout = false; Charger(); } but = 0; Trier(); } }
        else if (c == L' ' && Maintenant() - frappeT > .9) { if (cur >= 0 && !Choix().empty()) Oeil(); } else if (c >= 32) { double t = Maintenant(); if (t - frappeT > .9) frappe.clear(); frappeT = t; frappe += c; wstring f = SansAccent(frappe); int n = (int)vus.size(), d = std::max(0, frappe.size() == 1 ? cur + 1 : cur); for (int i = 0; i < n; i++) { int k = (d + i) % n; if (SansAccent(tous[vus[k]].nom).rfind(f, 0) == 0) { Seul(k); Montrer_(k); break; } } } Redessiner();
    }
    void Molette(float d) override { but = std::clamp(but - d * (grille ? GH : LI * 3), 0.f, Max()); Redessiner(); }
    bool Deplacable(float, float y) override { return y < 48; }

    // ── Glisser-déposer ──
    void Tirer() { vector<PIDLIST_ABSOLUTE> v; for (auto e : Choix()) if (auto p = ILCreateFromPathW(e->chemin.c_str())) v.push_back(p); ComPtr<IDataObject> d; if (!v.empty() && SUCCEEDED(DonneesDe(v, &d))) { DWORD e = 0; moi = d; SHDoDragDrop(h, d.Get(), nullptr, DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &e); moi.Reset(); } for (auto p : v) ILFree(p); }
    struct Cote { Rf r; wstring c; }; vector<Cote> cotes; wstring vers;
    wstring Arrivee(POINTL p, int& i) { POINT q{ p.x, p.y }; ScreenToClient(h, &q); float x = q.x / ech, y = q.y / ech; i = -1; for (auto& c : cotes) if (x >= c.r.left && x < c.r.right && y >= c.r.top && y < c.r.bottom) return c.c == L"pc" ? L"" : c.c; if (Special() || Poubelle()) return Poubelle() ? L"corbeille" : L""; int k = Dessous(x, y); if (k >= 0 && tous[vus[k]].dossier && !(moi && tous[vus[k]].sel)) { i = k; return tous[vus[k]].chemin; } return O().chemin; }
    struct DepotFichiers : IDropTarget {
        Fichiers* f; vector<wstring> v; ULONG __stdcall AddRef() override { return 2; } ULONG __stdcall Release() override { return 1; } HRESULT __stdcall QueryInterface(REFIID i, void** p) override { if (i == IID_IUnknown || i == IID_IDropTarget) { *p = this; return S_OK; } *p = nullptr; return E_NOINTERFACE; }
        void Effet(DWORD k, POINTL p, DWORD* e) { int i; wstring d = f->Arrivee(p, i); if (i != f->cible || d != f->vers) { f->cible = i; f->vers = d; f->Redessiner(); } if (d.empty() || v.empty() || (f->moi && d == f->O().chemin)) { *e = DROPEFFECT_NONE; return; } bool meme = d == L"corbeille" || (towupper(d[0]) == towupper(v[0][0]) && d[1] == v[0][1]); DWORD q = (k & MK_CONTROL) ? DROPEFFECT_COPY : (k & MK_SHIFT) || meme ? DROPEFFECT_MOVE : DROPEFFECT_COPY; if (!(*e & q)) q = *e & (DROPEFFECT_COPY | DROPEFFECT_MOVE); if (q == (DROPEFFECT_COPY | DROPEFFECT_MOVE)) q = DROPEFFECT_COPY; *e = q; }
        HRESULT __stdcall DragEnter(IDataObject* o, DWORD k, POINTL p, DWORD* e) override { v = FichiersDans(o); Effet(k, p, e); return S_OK; } HRESULT __stdcall DragOver(DWORD k, POINTL p, DWORD* e) override { Effet(k, p, e); return S_OK; } HRESULT __stdcall DragLeave() override { f->cible = -1; f->vers.clear(); f->Redessiner(); return S_OK; }
        HRESULT __stdcall Drop(IDataObject*, DWORD k, POINTL p, DWORD* e) override { Effet(k, p, e); wstring d = f->vers; DWORD q = *e; DragLeave(); if (q != DROPEFFECT_NONE) f->Deposer(v, d, q == DROPEFFECT_MOVE); *e = DROPEFFECT_NONE; return S_OK; }
    } depot{};

    LRESULT Message(UINT m, WPARAM w, LPARAM l, bool& f) override {
        float x = GET_X_LPARAM(l) / ech, y = GET_Y_LPARAM(l) / ech; auto dans = [&] { return !Special() && oeil.empty() && x >= zl.left && x < zl.right - 12 && y >= zl.top && y < zl.bottom; };
        switch (m) {
        case WM_APP + 50: { f = true; bool r = foyer == 30; Recevoir((Lecture*)l); if (r && cur >= 0) { foyer = 0; Renommer(); } return 0; }
        case WM_APP + 51: f = true; if (renomme < 0 && !chercheTout) SetTimer(h, 9, 160, nullptr); return 0;
        case WM_APP + 52: { f = true; std::unique_ptr<Vignette> v((Vignette*)l); vign[v->cle] = v->w ? BitmapDe(v->px.data(), v->w, v->h) : nullptr; Redessiner(); return 0; }
        case WM_APP + 5: f = true; Renommer(); return 0;
        case WM_APP + 53: {                      // choisi dans le menu complet
            f = true; auto v = Choix(); if (v.empty()) return 0; wstring c = v[0]->chemin; if (w == 1) OuvrirChoix(); else if (w == 2) NouvelOnglet(c); else if (w == 4) Compresser(); else if (w == 5) Extraire();
            else if (w == 3) { auto i = std::find(favoris.begin(), favoris.end(), c); if (i != favoris.end()) favoris.erase(i); else favoris.push_back(c); Garder(); Redessiner(); } return 0; }
        case WM_TIMER: if (w == 9) { f = true; KillTimer(h, 9); if (renomme < 0) Charger(true); } return 0;
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: {
            SetFocus(h); fige = false; if (!oeil.empty()) { oeil.clear(); Redessiner(); f = true; return 0; } if (renomme >= 0) { Rf r = renom.r; if (x >= r.left - 6 && x < r.right + 6 && y >= r.top && y < r.bottom) { f = true; renom.Souris(x, false); Redessiner(); return 0; } Valider(); } if (!dans()) { if (foyer == 1) foyer = 0; return 0; } f = true; foyer = 0; int i = Dessous(x, y); bool ctrl = (w & MK_CONTROL), maj = (w & MK_SHIFT);
            if (m == WM_LBUTTONDBLCLK) { if (i >= 0) OuvrirUn(tous[vus[i]]); return 0; } if (m == WM_MBUTTONDOWN) { if (i >= 0 && tous[vus[i]].dossier) NouvelOnglet(tous[vus[i]].chemin); return 0; }
            if (i < 0) { if (!ctrl && !maj) Rien(); if (m == WM_LBUTTONDOWN) { rect = true; ra = rc = x; rb = rd = y + reste; SetCapture(h); } } else { auto& e = tous[vus[i]]; if (m == WM_LBUTTONDOWN && ctrl) { e.sel = !e.sel; cur = ancre = i; } else if (m == WM_LBUTTONDOWN && maj) Jusque(i); else if (!e.sel) Seul(i); else { cur = i; gauche = m == WM_LBUTTONDOWN; } if (m == WM_LBUTTONDOWN) { presse = true; pa = { GET_X_LPARAM(l), GET_Y_LPARAM(l) }; SetCapture(h); } } Redessiner(); return 0; }
        case WM_MOUSEMOVE:
            if (rect) { f = true; rc = x; rd = y + reste; if (y > zl.bottom) but = std::min(Max(), but + 14); if (y < zl.top) but = std::max(0.f, but - 14); float a = std::min(ra, rc), b = std::max(ra, rc), c = std::min(rb, rd), d = std::max(rb, rd); for (int i = 0; i < (int)vus.size(); i++) { Rf r = Case(i); tous[vus[i]].sel = r.left < b && r.right > a && r.top < d && r.bottom > c && (grille || a < zl.right); } Redessiner(); return 0; }
            if (presse && (abs(GET_X_LPARAM(l) - pa.x) > 6 || abs(GET_Y_LPARAM(l) - pa.y) > 6)) { f = true; presse = gauche = false; ReleaseCapture(); if (!Poubelle()) Tirer(); return 0; }
            { int i = dans() ? Dessous(x, y) : -1; if (i != vise) { vise = i; Redessiner(); } } return 0;
        case WM_LBUTTONUP: tire = fige = false; if (rect || presse) { f = true; if (presse && gauche && !(w & (MK_CONTROL | MK_SHIFT))) Seul(cur); rect = presse = gauche = false; ReleaseCapture(); Redessiner(); } return 0;
        case WM_RBUTTONUP: if (dans()) { f = true; Menu(Dessous(x, y), { GET_X_LPARAM(l), GET_Y_LPARAM(l) }); } return 0;
        case WM_MOUSELEAVE: if (vise >= 0) { vise = -1; Redessiner(); } return 0;
        case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE && renomme >= 0) Valider(); return 0;
        } return 0;
    }
    void Ferme() override { Garder(); PostQuitMessage(0); }

    // ── Dessin ──
    void Demander(const wstring& c, int n) { if (vign.count(c) || dem.count(c)) return; if (!h) { vign[c] = nullptr; ComPtr<IShellItemImageFactory> f; HBITMAP b = nullptr; vector<uint32_t> px; int w, ht; if (SUCCEEDED(SHCreateItemFromParsingName(c.c_str(), nullptr, IID_PPV_ARGS(&f))) && SUCCEEDED(f->GetImage({ n, n }, VraieIcone(ExtDe(c)) ? SIIGBF_ICONONLY : SIIGBF_THUMBNAILONLY, &b)) && PixelsDe(b, px, w, ht)) vign[c] = BitmapDe(px.data(), w, ht); if (b) DeleteObject(b); return; } dem.insert(c); std::lock_guard<std::mutex> l(g_file.m); if (!g_file.la) { g_file.la = true; std::thread(Vignettes, h).detach(); } g_file.q.push_back({ c, n }); g_file.cv.notify_one(); }
    void Icone_(Toile& g, const Element& e, Rf r) {
        float a = e.attr & FILE_ATTRIBUTE_HIDDEN ? .5f : 1; if (e.dossier) { g.Dossier(r, Embleme(e.chemin), a); return; }
        if (ALaVignette(e.ext) || VraieIcone(e.ext)) { Demander(e.chemin, 128); auto i = vign.find(e.chemin); if (i != vign.end() && i->second) { float p = VraieIcone(e.ext) ? (r.right - r.left) * .06f : 0; g.ImageDans(i->second.Get(), { r.left + p, r.top + p, r.right - p, r.bottom - p }, a, p ? 0 : (r.right - r.left) * .1f); return; } } g.Feuille(r, e.ext, a);
    }
    bool Rond(Toile& g, int id, const char* ic, float x, float y, Fn f, bool on = true, bool actif = false) { Rf r = Boite(x, y, 36, 36); if (actif) g.Plein(r, 12, T.plein); if (on) { g.Plein(r, 12, Fondu(T.plein, Sur(id))); Ajouter(id, r, f); } g.Icone(ic, x + 18, y + 18, 17, on ? T.texte : Fondu(T.doux, .4f)); return on; }
    void Champ_(Toile& g, Champ& c, int id, int num, Rf r, const wstring& ind) { c.Peindre(g, r, 13.5f, 500, foyer == num, ind); Ajouter(id, { r.left - 30, r.top, r.right, r.bottom }, {}); zones.back().glisse = [this, &c, num](float x, float) { if (fige) return; if (foyer != num) { if (renomme >= 0) Valider(); foyer = num; } c.Souris(x, tire); tire = true; }; }
    void Peindre(Toile& g) override {
        float LL = L(), HH = Ha(); g.Plein({ 0, 0, LL, HH }, 0, T.fond); float x = cote + 6; cotes.clear();
        // côté
        g.Symbole(30, 26, 22); g.Texte(L"Fichiers", { 50, 8, cote, 44 }, 16, 650, T.texte); float y = 58; int id = 100;
        auto ligne = [&](const wstring& c, const char* ic, bool dossier) { if (y > HH - 40) return; Rf r = Boite(10, y, cote - 16, 34); bool la = O().chemin == c; bool ci = !vers.empty() && vers == c && cible < 0; float s = Sur(id); g.Plein(r, 11, la ? T.plein : Fondu(T.plein, s * .7f)); if (la) g.Nacre(Boite(10, y + 10, 3, 14), 1.5f); if (ci) g.NacreContour(r, 11, 1, 1.5f); if (dossier) g.Dossier(Boite(21, y + 6, 22, 22), Embleme(c)); else if (c.size() == 3) g.Disque(Boite(20, y + 5, 24, 24)); else g.Icone(ic, 32, y + 17, 18, la ? T.texte : T.doux); g.Texte(NomCourant(c), { 52, y, cote - 12, y + 34 }, 13.5f, la ? 650 : 500, la ? T.texte : Entre(T.doux, T.texte, .55f)); cotes.push_back({ r, c }); wstring k = c; Ajouter(id++, r, [this, k] { Aller(k); }, dossier || c == L"corbeille" ? Fn([this, k] { POINT p; GetCursorPos(&p); auto f = std::find(favoris.begin(), favoris.end(), k); vector<Entree> e{ { "plus", L"Nouvel onglet", [this, k] { NouvelOnglet(k); } } }; if (f != favoris.end()) e.push_back({ "epingle", L"Détacher du côté", [this, k] { favoris.erase(std::find(favoris.begin(), favoris.end(), k)); Garder(); Redessiner(); } }); MenuPetit(p.x, p.y, e); }) : Fn(), [this, k] { NouvelOnglet(k); }); y += 36; };
        ligne(L"pc", "ecran", false); y += 6; for (auto i : { FOLDERID_Desktop, FOLDERID_Downloads, FOLDERID_Documents, FOLDERID_Pictures, FOLDERID_Videos, FOLDERID_Music }) { static std::map<unsigned, wstring> m; auto& c = m[i.Data1]; if (c.empty()) c = Connu(i); if (!c.empty()) ligne(c, nullptr, true); } if (!favoris.empty()) { y += 6; g.Plein({ 22, y, cote - 18, y + 1 }, 0, T.trait); y += 7; for (auto& f : vector<wstring>(favoris)) ligne(f, nullptr, true); }
        y += 6; g.Plein({ 22, y, cote - 18, y + 1 }, 0, T.trait); y += 7; for (int i = 0; i < 26; i++) if (GetLogicalDrives() >> i & 1) { wstring d = Format(L"%c:\\", L'A' + i); UINT t = GetDriveTypeW(d.c_str()); if (t == DRIVE_FIXED || t == DRIVE_REMOVABLE || t == DRIVE_REMOTE) ligne(d, nullptr, false); } ligne(L"corbeille", "corbeille", false);
        // onglets
        float ox = x, dispo = LL - x - 176, ow = std::min(190.f, dispo / on.size()); for (int i = 0; i < (int)on.size(); i++) { Rf r = Boite(ox, 8, ow - 4, 34); bool la = i == io; float s = Sur(20 + i * 2); g.Plein(r, 12, la ? T.carte : Fondu(T.plein, s)); if (la) g.Contour(r, 12, T.trait); g.Texte(NomCourant(on[i].chemin), { r.left + 13, r.top, r.right - 28, r.bottom }, 13, la ? 600 : 500, la ? T.texte : T.doux); Ajouter(20 + i * 2, r, [this, i] { Changer(i); }, {}, [this, i] { FermerOnglet(i); }); if (on.size() > 1) { Rf c = Boite(r.right - 26, 15, 20, 20); g.Plein(c, 7, Fondu(T.appui, Sur(21 + i * 2))); g.Icone("croix", r.right - 16, 25, 11, T.doux, 2.2f); Ajouter(21 + i * 2, c, [this, i] { FermerOnglet(i); }); } ox += ow; }
        { Rf r = Boite(ox + 2, 9, 32, 32); g.Plein(r, 11, Fondu(T.plein, Sur(10))); g.Icone("plus", ox + 18, 25, 15, T.doux, 2); Ajouter(10, r, [this] { NouvelOnglet(L"pc"); }); } Boutons(g, LL - 8, 9, 11);
        // outils
        y = 50; Rond(g, 1, "gauche", x, y, [this] { Reculer(); }, !O().avant.empty()); Rond(g, 2, "droite", x + 38, y, [this] { Avancer(); }, !O().apres.empty()); Rond(g, 3, "haut", x + 76, y, [this] { Monter(); }, !Special());
        { Rf r = Boite(x + 114, y, 36, 36); float s = Sur(12), k = std::min(1.f, (float)(Maintenant() - tourT) / .7f), e = 1 - powf(1 - k, 3); if (k < 1) bouge = true; g.Plein(r, 12, Fondu(T.plein, s)); g.Tourne("actualiser", x + 132, y + 18, 17, T.texte, 1.75f, e * 360); Ajouter(12, r, [this] { Actualiser(); }); }
        float dr = LL - 10; Rond(g, 4, grille ? "liste" : "grille", dr - 36, y, [this] { grille = !grille; but = 0; Garder(); if (cur >= 0) { Rendre(); Montrer_(cur); } Redessiner(); }, !Special()); Rond(g, 5, "trier", dr - 74, y, [this] { POINT p; GetCursorPos(&p); MenuPetit(p.x, p.y, MenuTri()); }, !Special()); Rond(g, 6, Poubelle() ? "corbeille" : "plus", dr - 112, y, [this] { if (Poubelle()) { Vider(); return; } POINT p; GetCursorPos(&p); MenuPetit(p.x, p.y, { { "dossier", L"Nouveau dossier", [this] { NouveauDossier(); } }, { "document", L"Nouveau texte", [this] { NouveauTexte(); } } }); }, Poubelle() ? !tous.empty() : Ecrivable());
        float cw = std::clamp((LL - x) * .24f, 130.f, 250.f); Rf rc_ = Boite(dr - 120 - cw, y, cw, 36), ra_ = { x + 158, y, dr - 128 - cw, y + 36 }; for (auto q : { rc_, ra_ }) { g.Plein(q, 12, T.carte); g.Contour(q, 12, T.trait); } if (foyer == 2) g.NacreContour(rc_, 12, .9f); if (foyer == 1) g.NacreContour(ra_, 12, .9f);
        g.Icone("chercher", rc_.left + 19, y + 18, 15, T.doux); if (!Special()) Champ_(g, cherche, 7, 2, { rc_.left + 36, y, rc_.right - 10, y + 36 }, chercheTout && charge ? L"Recherche" : L"Chercher");
        if (foyer == 1) Champ_(g, adresse, 8, 1, { ra_.left + 14, y, ra_.right - 10, y + 36 }, L"Chemin"); else {
            Ajouter(8, ra_, {}); zones.back().glisse = [this](float, float) { if (foyer != 1) { Adresse(); fige = true; } }; vector<std::pair<wstring, wstring>> s; wstring c = O().chemin; if (Special() || Poubelle()) s.push_back({ NomCourant(c), c }); else { while (true) { wstring k = c.size() == 2 ? c + L"\\" : c; s.insert(s.begin(), { k.size() == 3 ? NomCourant(k) : NomDe(k), k }); if (k.size() <= 3) break; c = DossierDe(c); if (c.size() < 2 || c == L"\\") break; } }
            float tot = 0; vector<float> lw; for (auto& p : s) { lw.push_back(std::min(240.f, g.Largeur(p.first, 13.5f, 550) + 16)); tot += lw.back() + 14; } size_t d = 0; while (tot > ra_.right - ra_.left - 24 && d + 1 < s.size()) tot -= lw[d++] + 14; float bx = ra_.left + 8; for (size_t i = d; i < s.size(); i++) { Rf r = Boite(bx, y + 5, lw[i], 26); float q = Sur(60 + (int)i); g.Plein(r, 8, Fondu(T.plein, q)); g.Texte(s[i].first, r, 13.5f, 550, i + 1 == s.size() ? T.texte : Entre(T.doux, T.texte, q), Centre); wstring k = s[i].second; Ajouter(60 + (int)i, r, [this, k] { if (k != O().chemin) Aller(k); }); bx += lw[i]; if (i + 1 < s.size()) g.Icone("droite", bx + 7, y + 18, 11, T.doux, 2); bx += 14; }
        }
        // contenu
        Rf ct{ x, 94, LL - 10, HH - 36 }; g.Plein(ct, 16, T.carte); g.Contour(ct, 16, T.trait); if (!vers.empty() && cible < 0 && vers == O().chemin) g.NacreContour(ct, 16, .9f, 1.5f);
        if (Special()) { PeindrePC(g, ct); return; } float cd = 158, ctp = 140, ctl = 92; bool lt = ct.right - ct.left > 620; if (!lt) ctp = 0; zl = ct; if (!grille) { zl.top += 36; const wchar_t* n[] = { L"Nom", Poubelle() ? L"Supprimé" : L"Modifié", L"Type", L"Taille" }; float px[] = { ct.left + 50, ct.right - 20 - ctl - ctp - cd, ct.right - 20 - ctl - ctp, ct.right - 20 - ctl }, pw[] = { px[1] - px[0], cd, ctp, ctl }; for (int i = 0; i < 4; i++) { if (i == 2 && !lt) continue; Rf r = Boite(px[i], ct.top + 4, pw[i] - 6, 30); float w = g.Largeur(n[i], 12.5f, 600); g.Texte(n[i], r, 12.5f, 600, Entre(T.doux, T.texte, std::max(Sur(70 + i), tri == i ? 1.f : 0.f)), i == 3 ? Droite : Gauche); if (tri == i) g.Icone(sens ? "haut" : "bas", i == 3 ? r.right - w - 10 : r.left + w + 10, ct.top + 19, 11, T.doux, 2.2f); Ajouter(70 + i, r, [this, i] { TriPar(i); }); } g.Plein({ ct.left + 14, ct.top + 36, ct.right - 14, ct.top + 37 }, 0, T.trait); } zl.bottom -= 4;
        but = std::clamp(but, 0.f, Max()); reste = Anim(-1, but, 22); g.Decouper(zl); int c = grille ? Col() : 1; float pas = grille ? GH : LI; int i0 = std::max(0, (int)(reste / pas) - 1) * c, i1 = std::min((int)vus.size(), ((int)((reste + zl.bottom - zl.top) / pas) + 2) * c);
        for (int i = i0; i < i1; i++) {
            auto& e = tous[vus[i]]; Rf r = Case(i); r.top -= reste; r.bottom -= reste; Coul tx = e.attr & FILE_ATTRIBUTE_HIDDEN ? T.doux : T.texte; Rf q = grille ? Rf{ r.left + 4, r.top + 2, r.right - 4, r.bottom - 2 } : Rf{ r.left, r.top + 1, r.right, r.bottom - 1 }; float ry = grille ? 14.f : 10.f;
            if (e.sel) { g.Plein(q, ry, Fondu(T.acc[1], T.clair ? .34f : .20f)); } else if (i == vise) g.Plein(q, ry, Fondu(T.plein, .8f)); if (i == cible) g.NacreContour(q, ry, 1, 1.5f); else if (i == cur && e.sel && active && Choix1()) g.Contour(q, ry, Fondu(T.acc[1], .55f));
            if (grille) { Icone_(g, e, Boite((r.left + r.right) / 2 - 33, r.top + 9, 66, 66)); if (renomme == i) { Rf b{ r.left + 6, r.top + 82, r.right - 6, r.top + 108 }; g.Plein(b, 8, T.fond); g.NacreContour(b, 8, .9f); renom.Peindre(g, { b.left + 7, b.top, b.right - 7, b.bottom }, 12.5f, 500, true); } else g.Texte(e.nom, { r.left + 9, r.top + 81, r.right - 9, r.bottom - 8 }, 12.5f, 500, tx, Centre, true); }
            else {
                Icone_(g, e, Boite(r.left + 10, r.top + 6, 24, 24)); float nx = ct.left + 50, fx = ct.right - 20 - ctl - ctp - cd; if (renomme == i) { Rf b{ nx - 8, r.top + 4, std::min(fx - 10, nx + 420), r.bottom - 4 }; g.Plein(b, 8, T.fond); g.NacreContour(b, 8, .9f); renom.Peindre(g, { b.left + 8, b.top, b.right - 8, b.bottom }, 13.5f, 500, true); } else { float lw = std::min(g.Largeur(e.nom, 13.5f, 500), fx - 12 - nx); g.Texte(e.nom, { nx, r.top, fx - 12, r.bottom }, 13.5f, 500, tx); if (!e.origine.empty() && fx - nx - lw > 90) g.Texte(Poubelle() ? DossierDe(e.origine) : e.origine, { nx + lw + 14, r.top, fx - 12, r.bottom }, 12, 450, T.doux); }
                g.Texte(DateTexte(e.date), { fx, r.top, fx + cd - 8, r.bottom }, 12.5f, 450, T.doux); if (lt) g.Texte(TypeDe(e.ext, e.dossier), { fx + cd, r.top, fx + cd + ctp - 8, r.bottom }, 12.5f, 450, T.doux); if (!e.dossier || e.taille) g.Texte(TailleTexte(e.taille), { ct.right - 20 - ctl, r.top, ct.right - 26, r.bottom }, 12.5f, 450, T.doux, Droite);
            }
        }
        if (rect) { Rf q{ std::min(ra, rc), std::min(rb, rd) - reste, std::max(ra, rc), std::max(rb, rd) - reste }; g.Plein(q, 7, Fondu(T.acc[1], .14f)); g.NacreContour(q, 7, .9f); } g.FinDecouper();
        if (vus.empty() && !charge) { float cy = (zl.top + zl.bottom) / 2; if (message.empty() && cherche.t.empty()) { if (Poubelle()) g.Icone("corbeille", (ct.left + ct.right) / 2, cy - 22, 44, T.doux, 1.2f); else g.Dossier(Boite((ct.left + ct.right) / 2 - 32, cy - 54, 64, 64), nullptr, .5f); } g.Texte(!message.empty() ? message : cherche.t.empty() ? (Poubelle() ? L"Corbeille vide" : L"Dossier vide") : L"Aucun résultat", { ct.left, cy + 14, ct.right, cy + 44 }, 14, 550, T.doux, Centre); }
        if (Max() > 0) { float v = zl.bottom - zl.top - 12, th = std::max(36.f, v * (zl.bottom - zl.top) / Haut()), ty = zl.top + 6 + (v - th) * (reste / Max()), s = Anim(-2, survol == 9 || appui == 9 ? 1.f : 0.f); Rf b{ ct.right - 9 - s * 2, ty, ct.right - 5, ty + th }; g.Plein(b, 3, Fondu(T.doux, .35f + .35f * s)); Ajouter(9, { ct.right - 13, zl.top, ct.right, zl.bottom }, {}); float t0 = zl.top + 6; zones.back().glisse = [this, th, v, t0](float, float my) { but = std::clamp((my - t0 - th / 2) / std::max(1.f, v - th), 0.f, 1.f) * Max(); anims[-1] = but; }; }
        // pied
        auto ch = Choix(); uint64_t t = 0; for (auto e : ch) t += e->taille; wstring p = Format((int)vus.size() > 1 ? L"%d éléments" : L"%d élément", (int)vus.size()); if (!ch.empty()) p += Format(ch.size() > 1 ? L"   ·   %d sélectionnés" : L"   ·   %d sélectionné", (int)ch.size()) + (t ? L"   ·   " + TailleTexte(t) : L""); g.Texte(p, { x + 8, HH - 34, LL - 200, HH - 4 }, 12.5f, 500, T.doux); if (total) g.Texte(TailleTexte(libre) + L" libres", { LL - 220, HH - 34, LL - 20, HH - 4 }, 12.5f, 500, T.doux, Droite);
        if (!oeil.empty()) { g.Plein({ 0, 0, LL, HH }, 0, C(0x05060A, .72f)); auto i = vign.find(L"!" + oeil); Rf q{ 60, 50, LL - 60, HH - 90 }; if (i != vign.end() && i->second) g.ImageDans(i->second.Get(), q, 1, 10); else g.Feuille(Boite(LL / 2 - 70, HH / 2 - 100, 140, 140), ExtDe(oeil)); g.Texte(NomDe(oeil), { 60, HH - 74, LL - 60, HH - 36 }, 15, 600, C(0xFFFFFF), Centre); zones.clear(); }
    }
    bool Choix1() { return true; }
    void PeindrePC(Toile& g, Rf ct) {
        zl = {}; float w = ct.right - ct.left - 40, x = ct.left + 20, y = ct.top + 18; g.Texte(L"Dossiers", Boite(x, y, 200, 26), 14.5f, 650, T.texte); y += 36; int c = std::max(2, (int)(w / 190)), i = 0; float cw = (w - (c - 1) * 12) / c;
        for (auto id : { FOLDERID_Desktop, FOLDERID_Downloads, FOLDERID_Documents, FOLDERID_Pictures, FOLDERID_Videos, FOLDERID_Music }) { wstring d = Connu(id); if (d.empty()) continue; Rf r = Boite(x + (i % c) * (cw + 12), y + (i / c) * 78, cw, 66); float s = Sur(200 + i); g.Plein(r, 15, T.fond); g.Plein(r, 15, Fondu(T.plein, s)); g.Contour(r, 15, T.trait); g.Dossier(Boite(r.left + 12, r.top + 12, 42, 42), Embleme(d)); g.Texte(NomCourant(d), { r.left + 66, r.top, r.right - 10, r.bottom }, 14, 600, T.texte); Ajouter(200 + i, r, [this, d] { Aller(d); }, {}, [this, d] { NouvelOnglet(d); }); i++; }
        y += ((i + c - 1) / c) * 78 + 14; g.Texte(L"Disques", Boite(x, y, 200, 26), 14.5f, 650, T.texte); y += 36; c = std::max(1, (int)(w / 290)); cw = (w - (c - 1) * 12) / c; i = 0;
        for (int k = 0; k < 26; k++) if (GetLogicalDrives() >> k & 1) { wstring d = Format(L"%c:\\", L'A' + k); UINT t = GetDriveTypeW(d.c_str()); if (t != DRIVE_FIXED && t != DRIVE_REMOVABLE && t != DRIVE_REMOTE) continue; ULARGE_INTEGER a{}, b{}; if (!GetDiskFreeSpaceExW(d.c_str(), &a, &b, nullptr) || !b.QuadPart) continue; Rf r = Boite(x + (i % c) * (cw + 12), y + (i / c) * 100, cw, 88); if (r.top > ct.bottom) break; float s = Sur(220 + i), p = 1 - (float)((double)a.QuadPart / b.QuadPart); g.Plein(r, 15, T.fond); g.Plein(r, 15, Fondu(T.plein, s)); g.Contour(r, 15, T.trait); g.Disque(Boite(r.left + 14, r.top + 12, 44, 44)); g.Texte(NomCourant(d), { r.left + 70, r.top + 12, r.right - 12, r.top + 36 }, 14, 600, T.texte); g.Texte(TailleTexte(a.QuadPart) + L" libres sur " + TailleTexte(b.QuadPart), { r.left + 70, r.top + 34, r.right - 12, r.top + 54 }, 12, 500, T.doux); Rf ba{ r.left + 16, r.bottom - 20, r.right - 16, r.bottom - 13 }; g.Plein(ba, 3.5f, T.plein); Rf bp = ba; bp.right = ba.left + (ba.right - ba.left) * p; if (p > .92f) g.Plein(bp, 3.5f, T.rouge); else g.Nacre(bp, 3.5f); Ajouter(220 + i, r, [this, d] { Aller(d); }, {}, [this, d] { NouvelOnglet(d); }); i++; }
    }
};
int FenetreFichiers(const wstring& ch, const wstring& sel) {
    static Fichiers f; f.Prefs(); f.on.push_back({}); Moniteur m = Moniteurs()[0]; if (g_ecran < 0) { POINT p; GetCursorPos(&p); m = MoniteurDe(p); } f.ech = m.ech; f.Creer(); int w = std::min((int)(f.LG * m.ech), (int)(m.travail.right - m.travail.left)), h = std::min((int)(f.HT * m.ech), (int)(m.travail.bottom - m.travail.top)); int n = (GetTickCount() / 1000 % 5) * 22;
    if (!g_essai) { ComPtr<IPropertyStore> ps; if (SUCCEEDED(SHGetPropertyStoreForWindow(f.h, IID_PPV_ARGS(&ps)))) { PROPVARIANT v; InitPropVariantFromString(L"Microsoft.Windows.Explorer", &v); ps->SetValue(PKEY_AppUserModel_ID, v); PropVariantClear(&v); } }
    f.Placer(std::min((m.travail.left + m.travail.right - w) / 2 + n, m.travail.right - w), std::min((m.travail.top + m.travail.bottom - h) / 2 + n, m.travail.bottom - h), w, h); f.depot.f = &f; RegisterDragDrop(f.h, &f.depot); f.choisir = sel; f.Aller(ch.empty() ? L"pc" : ch); f.Montrer(!g_essai);
    if (g_essai && !Env(L"NACRE_SEL").empty()) SetTimer(f.h, 9, 400, nullptr); MSG g; while (GetMessageW(&g, nullptr, 0, 0) > 0) { TranslateMessage(&g); DispatchMessageW(&g); } RevokeDragDrop(f.h); return 0;
}
void PhotosFichiers(const wstring& d, const wstring& dossier) {
    { Fichiers f; f.ech = 1; f.on.push_back({}); f.Placer(0, 0, 1160, 740); f.O().chemin = L"pc"; f.Photo(d + L"\\fichiers-pc.png"); f.O().chemin = dossier; f.O().avant.push_back(L"pc"); f.on.push_back({ L"corbeille" }); f.Charger(); f.Photo(d + L"\\fichiers-liste.png"); if (f.vus.size() > 4) { f.Seul(1); f.tous[f.vus[3]].sel = true; f.vise = 2; } f.grille = true; f.Photo(d + L"\\fichiers-grille.png"); if (f.vus.size() > 2) { f.grille = false; f.cur = 2; f.Renommer(); f.Photo(d + L"\\fichiers-renommer.png"); } }
}
