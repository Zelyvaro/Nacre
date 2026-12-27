#include "fenetre.h"
#include "dialogue.h"
#include <shlobj.h>
#include <atomic>

static void Attendre(Surface& s) { MSG m; while ((s.visible || s.phase) && GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } }
static void Centre_(Fenetre& f, HWND parent, float w, float h) {
    if (!parent || !IsWindowVisible(parent)) { f.Centrer(w, h); return; } RECT r; GetWindowRect(parent, &r); POINT c{ (r.left + r.right) / 2, (r.top + r.bottom) / 2 }; f.ech = MoniteurDe(c).ech; int lw = (int)((w + 2 * MF) * f.ech), lh = (int)((h + 2 * MF) * f.ech); f.Placer(c.x - lw / 2, c.y - lh / 2, lw, lh);
}

// ── Question ──
struct Dialogue : Fenetre {
    const char* ic = "info"; wstring titre, texte; vector<wstring> b; bool rouge = false; int choix = -1; double fin = 0; Dialogue() { quitte = false; topmost = true; }
    const wchar_t* Nom() override { return L"Question Nacre"; }
    float Hauteur_() { Toile g{ nullptr }; return 28 + 34 + 10 + g.Hauteur(texte, 14, 450, 336) + 28 + 46 + 24; }
    void Rep(int i) { choix = i; Cacher(); }
    LRESULT Message(UINT m, WPARAM w, LPARAM, bool& f) override { if (m == WM_TIMER && w == 31) { f = true; if (Maintenant() > fin) { KillTimer(h, 31); Cacher(); } Redessiner(); } return 0; }
    void Touche(UINT k) override { if (k == VK_ESCAPE || k == VK_F4) Cacher(); else if (k == VK_RETURN) Rep(0); }
    void Peindre(Toile& g) override {
        Rf p = Cadre(); g.Ombre(p, 24, 30, T.clair ? .22f : .5f); g.Plein(p, 24, T.fond); g.Contour(p, 24, T.trait); float x = p.left + 24, w = p.right - p.left - 48; Rf q = Boite(x, p.top + 26, 38, 38); if (rouge) g.Plein(q, 13, Fondu(T.rouge, .18f)); else g.Nacre(q, 13); g.Icone(ic, x + 19, p.top + 45, 19, rouge ? T.rouge : T.surAccent, 1.9f);
        g.Texte(titre, { x + 52, p.top + 26, x + w, p.top + 64 }, 17, 650, T.texte); g.Texte(texte, { x, p.top + 76, x + w, p.bottom - 84 }, 14, 450, T.doux, Gauche, true);
        int n = (int)b.size(); float bw = (w - (n - 1) * 10) / n, y = p.bottom - 68; if (n == 1) { bw = 130; x += w - 130; } for (int i = 0; i < n; i++) Bouton(g, 10 + i, Boite(x + i * (bw + 10), y, bw, 44), fin > 0 && i == n - 1 ? b[i] + Format(L" (%d)", std::max(0, (int)ceil(fin - Maintenant()))) : b[i], [this, i] { Rep(i); }, i == 0 ? (rouge ? 2 : 0) : 1);
    }
};
int Question(HWND parent, const char* ic, const wstring& ti, const wstring& te, vector<wstring> b, bool rouge, int delai) {
    Dialogue d; d.ic = ic; d.titre = ti; d.texte = te; d.b = std::move(b); d.rouge = rouge; d.Creer(WS_EX_TOOLWINDOW); Centre_(d, parent, 384, d.Hauteur_()); if (parent) EnableWindow(parent, FALSE); d.Montrer(!g_essai); if (delai) { d.fin = Maintenant() + delai; SetTimer(d.h, 31, 250, nullptr); } Attendre(d); if (parent) { EnableWindow(parent, TRUE); if (!g_essai) SetForegroundWindow(parent); } return d.choix;
}

// ── Presse-papiers de fichiers ──
static UINT Effet_() { static UINT f = RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT); return f; }
void CopierFichiers(const vector<wstring>& v, bool couper) {
    size_t n = sizeof(DROPFILES) + 2; for (auto& f : v) n += (f.size() + 1) * 2; HGLOBAL g = GlobalAlloc(GHND, n), e = GlobalAlloc(GHND, 4); auto d = (DROPFILES*)GlobalLock(g); d->pFiles = sizeof(DROPFILES); d->fWide = TRUE; auto p = (wchar_t*)(d + 1); for (auto& f : v) { wmemcpy(p, f.c_str(), f.size() + 1); p += f.size() + 1; } GlobalUnlock(g); *(DWORD*)GlobalLock(e) = couper ? DROPEFFECT_MOVE : DROPEFFECT_COPY | DROPEFFECT_LINK; GlobalUnlock(e);
    HWND h = GetForegroundWindow(); DWORD pid = 0; GetWindowThreadProcessId(h, &pid); if (pid != GetCurrentProcessId()) h = nullptr; for (int i = 0; i < 10; i++) { if (OpenClipboard(h)) { EmptyClipboard(); SetClipboardData(CF_HDROP, g); SetClipboardData(Effet_(), e); CloseClipboard(); return; } Sleep(30); } GlobalFree(g); GlobalFree(e);
}
static vector<wstring> Lire_(HDROP d) { vector<wstring> v; UINT n = DragQueryFileW(d, ~0u, nullptr, 0); for (UINT i = 0; i < n; i++) { wstring s(DragQueryFileW(d, i, nullptr, 0) + 1, 0); DragQueryFileW(d, i, s.data(), (UINT)s.size()); s.pop_back(); v.push_back(s); } return v; }
vector<wstring> FichiersCopies(bool& couper) { vector<wstring> v; couper = false; if (!IsClipboardFormatAvailable(CF_HDROP) || !OpenClipboard(nullptr)) return v; if (HANDLE d = GetClipboardData(CF_HDROP)) v = Lire_((HDROP)d); if (HANDLE e = GetClipboardData(Effet_())) if (auto p = (DWORD*)GlobalLock(e)) { couper = *p & DROPEFFECT_MOVE; GlobalUnlock(e); } CloseClipboard(); return v; }
vector<wstring> FichiersDans(IDataObject* d) { FORMATETC f{ CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; STGMEDIUM s{}; vector<wstring> v; if (d && SUCCEEDED(d->GetData(&f, &s))) { v = Lire_((HDROP)s.hGlobal); ReleaseStgMedium(&s); } return v; }

// ── Copie, déplacement, suppression : notre fenêtre de progression ──
struct Suivi_ { std::atomic<float> part{ 0 }; std::atomic<bool> stop{ false }, fini{ false }; std::mutex m; wstring nom; HRESULT r = S_OK; };
struct Puits : IFileOperationProgressSink {
    Suivi_* s; int fait = 0, total = 1; explicit Puits(Suivi_* x) : s(x) {} ULONG __stdcall AddRef() override { return 2; } ULONG __stdcall Release() override { return 1; } HRESULT __stdcall QueryInterface(REFIID i, void** p) override { if (i == IID_IUnknown || i == __uuidof(IFileOperationProgressSink)) { *p = this; return S_OK; } *p = nullptr; return E_NOINTERFACE; }
    HRESULT Etat() { return s->stop ? HRESULT_FROM_WIN32(ERROR_CANCELLED) : S_OK; } HRESULT Avant(IShellItem* i) { PWSTR n = nullptr; if (i && SUCCEEDED(i->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &n))) { std::lock_guard<std::mutex> l(s->m); s->nom = n; } CoTaskMemFree(n); return Etat(); }
    HRESULT __stdcall StartOperations() override { return S_OK; } HRESULT __stdcall FinishOperations(HRESULT) override { return S_OK; } HRESULT __stdcall PreRenameItem(DWORD, IShellItem*, LPCWSTR) override { return Etat(); } HRESULT __stdcall PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT __stdcall PreMoveItem(DWORD, IShellItem* i, IShellItem*, LPCWSTR) override { return Avant(i); } HRESULT __stdcall PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; } HRESULT __stdcall PreCopyItem(DWORD, IShellItem* i, IShellItem*, LPCWSTR) override { return Avant(i); } HRESULT __stdcall PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT __stdcall PreDeleteItem(DWORD, IShellItem* i) override { return Avant(i); } HRESULT __stdcall PostDeleteItem(DWORD, IShellItem*, HRESULT, IShellItem*) override { return S_OK; } HRESULT __stdcall PreNewItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; } HRESULT __stdcall PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT __stdcall UpdateProgress(UINT t, UINT f) override { if (t) s->part = (float)f / t; return Etat(); } HRESULT __stdcall ResetTimer() override { return S_OK; } HRESULT __stdcall PauseTimer() override { return S_OK; } HRESULT __stdcall ResumeTimer() override { return S_OK; }
};
struct Progres : Fenetre {
    Suivi_* s; wstring titre; bool inconnu = false; double t0 = Maintenant(); Progres() { quitte = false; topmost = true; } const wchar_t* Nom() override { return L"Copie Nacre"; } void Touche(UINT k) override { if (k == VK_ESCAPE) s->stop = true; }
    void Peindre(Toile& g) override {
        Rf p = Cadre(); g.Ombre(p, 24, 28, T.clair ? .22f : .5f); g.Plein(p, 24, T.fond); g.Contour(p, 24, T.trait); float x = p.left + 24, w = p.right - p.left - 48; float v = Anim(-1, s->part, 8); wstring n; { std::lock_guard<std::mutex> l(s->m); n = s->nom; }
        g.Texte(titre, { x, p.top + 18, x + w - 70, p.top + 48 }, 16.5f, 650, T.texte); if (!inconnu) g.Texte(Format(L"%d %%", (int)(v * 100 + .5f)), { x, p.top + 18, x + w, p.top + 48 }, 14, 600, T.doux, Droite); g.Texte(n, { x, p.top + 46, x + w, p.top + 70 }, 13, 450, T.doux); Rf b = Boite(x, p.top + 82, w, 8); g.Plein(b, 4, T.plein);
        if (inconnu) { float k = fmodf((float)(Maintenant() - t0) * .6f, 1.3f) - .3f; Rf q = b; q.left = std::max(b.left, x + w * k); q.right = std::min(b.right, x + w * (k + .3f)); if (q.right - q.left > 8) g.Nacre(q, 4); bouge = true; } else if (v > .01f) { Rf q = b; q.right = x + std::max(8.f, w * v); g.Nacre(q, 4); }
        Bouton(g, 3, Boite(x + w - 116, p.top + 106, 116, 40), s->stop ? L"Arrêt" : L"Annuler", [this] { s->stop = true; Redessiner(); }, 1);
    }
};
static bool Cache(wstring l, Suivi_* s) {        // programme de Windows sans fenêtre
    STARTUPINFOW si{ sizeof si }; PROCESS_INFORMATION p{}; if (!CreateProcessW(nullptr, l.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &p)) return false; while (WaitForSingleObject(p.hProcess, 150) == WAIT_TIMEOUT) if (s->stop) TerminateProcess(p.hProcess, 1); DWORD c = 1; GetExitCodeProcess(p.hProcess, &c); CloseHandle(p.hProcess); CloseHandle(p.hThread); return c == 0;
}
int Operation(int q, vector<wstring> v, const wstring& dest) {
    v.erase(std::remove_if(v.begin(), v.end(), [](auto& f) { return f.empty() || f[0] == L':'; }), v.end()); if (v.empty()) return 0; bool renommer = false;
    if (q == 2 && !IsUserAnAdmin()) {             // raccourcis du bureau commun à tous : Windows demande l'accord, puis un autre Nacre les jette
        wstring l; for (auto i = v.begin(); i != v.end();) { HANDLE h = CreateFileW(i->c_str(), DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr); if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_ACCESS_DENIED) { l += *i + L"\n"; i = v.erase(i); } else { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); ++i; } }
        if (!l.empty()) { wstring f = Donnees() + Format(L"\\liste-%u-%llu.txt", GetCurrentProcessId(), GetTickCount64()), a = L"--jeter \"" + f + L"\""; EcrireFichier(f, Utf8(l)); wchar_t moi[MAX_PATH]; GetModuleFileNameW(nullptr, moi, MAX_PATH); if ((INT_PTR)ShellExecuteW(nullptr, L"runas", moi, a.c_str(), nullptr, SW_SHOWNORMAL) <= 32) DeleteFileW(f.c_str()); if (v.empty()) return 0; }
    }
    if (q <= 1) {                                 // déplacer sur place : rien à faire ; copier sur place : un double ; ailleurs, on demande si des noms existent déjà
        vector<wstring> g; int pris = 0; wstring d = dest; while (d.size() > 3 && d.back() == L'\\') d.pop_back(); wstring db = d; if (db.back() != L'\\') db += L'\\'; bool ici = false;
        for (auto& f : v) { wstring s = DossierDe(f); if (s.size() == 2) s += L'\\'; bool m = !_wcsicmp(s.c_str(), d.c_str()); if (m && q == 1) continue; wstring b = Bas(f) + L"\\"; if (Bas(db).rfind(b, 0) == 0 && (GetFileAttributesW(f.c_str()) & FILE_ATTRIBUTE_DIRECTORY)) { Question(nullptr, "info", L"Impossible", L"Un dossier ne peut pas aller dans lui-même.", { L"OK" }); continue; } if (m) ici = true; else if (Existe(db + NomDe(f))) pris++; g.push_back(f); } v.swap(g); if (v.empty()) return 0;
        if (ici) renommer = true; else if (pris) { int r = Question(nullptr, "copier", pris > 1 ? Format(L"%d noms existent déjà", pris) : L"Ce nom existe déjà", pris > 1 ? L"Ils sont déjà dans « " + NomDe(d) + L" »." : L"« " + NomDe(v[0]) + L" » est déjà dans « " + (NomDe(d).empty() ? d : NomDe(d)) + L" ».", { L"Remplacer", L"Garder tout", L"Ignorer" }); if (r < 0) return 0; if (r == 1) renommer = true; if (r == 2) { v.erase(std::remove_if(v.begin(), v.end(), [&](auto& f) { return Existe(db + NomDe(f)); }), v.end()); if (v.empty()) return 0; } }
    }
    Suivi_ s; Progres f; f.s = &s; const wchar_t* t[] = { L"Copie", L"Déplacement", L"Mise à la corbeille", L"Suppression", L"Extraction", L"Compression" }; f.titre = t[q]; f.inconnu = q >= 4; if (q >= 4) s.nom = NomDe(q == 4 ? v[0] : dest);
    std::thread th([&] {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); auto cite = [](const wstring& x) { wstring r = L"'"; for (auto c : x) { r += c; if (c == L'\'') r += c; } return r + L"'"; }; wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH); wstring ps = L"\"" + wstring(sys) + L"\\WindowsPowerShell\\v1.0\\powershell.exe\" -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \"$ErrorActionPreference='Stop'; $ProgressPreference='SilentlyContinue'; ";
        if (q == 4) { CreateDirectoryW(dest.c_str(), nullptr); bool ok = Bas(v[0]).rfind(L".zip") == v[0].size() - 4 ? Cache(ps + L"Expand-Archive -LiteralPath " + cite(v[0]) + L" -DestinationPath " + cite(dest) + L" -Force\"", &s) : Cache(L"\"" + wstring(sys) + L"\\tar.exe\" -xf \"" + v[0] + L"\" -C \"" + dest + L"\"", &s); s.r = ok ? S_OK : E_FAIL; if (!ok) RemoveDirectoryW(dest.c_str()); }
        else if (q == 5) { wstring l; for (auto& x : v) l += (l.empty() ? L"" : L",") + cite(x); s.r = Cache(ps + L"Compress-Archive -LiteralPath " + l + L" -DestinationPath " + cite(dest) + L"\"", &s) ? S_OK : E_FAIL; if (FAILED(s.r)) DeleteFileW(dest.c_str()); }
        else {
            ComPtr<IFileOperation> o; ComPtr<IShellItem> d; Puits p(&s); DWORD c = 0; if (SUCCEEDED(s.r = CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&o)))) {
                o->SetOperationFlags(FOF_NOCONFIRMMKDIR | FOF_NOCONFIRMATION | FOF_SILENT | (q == 3 ? 0 : FOF_ALLOWUNDO) | (q == 2 ? FOFX_RECYCLEONDELETE : 0) | (renommer ? FOF_RENAMEONCOLLISION : 0)); if (q <= 1) s.r = SHCreateItemFromParsingName(dest.c_str(), nullptr, IID_PPV_ARGS(&d));
                if (SUCCEEDED(s.r)) { for (auto& x : v) { ComPtr<IShellItem> i; if (FAILED(SHCreateItemFromParsingName(x.c_str(), nullptr, IID_PPV_ARGS(&i)))) continue; if (q >= 2) o->DeleteItem(i.Get(), nullptr); else if (q == 1) o->MoveItem(i.Get(), d.Get(), nullptr, nullptr); else o->CopyItem(i.Get(), d.Get(), nullptr, nullptr); } o->Advise(&p, &c); s.r = o->PerformOperations(); o->Unadvise(c); }
            } o.Reset(); d.Reset();
        } CoUninitialize(); s.fini = true;
    });
    f.Creer(WS_EX_TOOLWINDOW); ULONGLONG t0 = GetTickCount64(); MSG m; while (!s.fini) { MsgWaitForMultipleObjects(0, nullptr, FALSE, 40, QS_ALLINPUT); while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } if (!f.visible && GetTickCount64() - t0 > 450) { f.Centrer(430, 166); f.Montrer(false); } if (f.visible) f.Redessiner(); }
    th.join(); if (f.visible) { s.part = 1; f.Cacher(); Attendre(f); } if (FAILED(s.r) && !s.stop && q >= 4) Question(nullptr, "info", L"Échec", q == 4 ? L"Cette archive n'a pas pu être ouverte." : L"L'archive n'a pas pu être créée.", { L"OK" }); return FAILED(s.r);
}

// ── Propriétés ──
struct Prop : Fenetre {
    wstring c; WIN32_FILE_ATTRIBUTE_DATA a{}; bool dos = false; std::atomic<uint64_t> t{ 0 }; std::atomic<int> nf{ 0 }, nd{ 0 }; std::atomic<bool> fini{ false }; std::thread th; ComPtr<ID2D1Bitmap> ic; const wchar_t* Nom() override { return L"Propriétés Nacre"; }
    ~Prop() { fini = true; if (th.joinable()) th.join(); } void Touche(UINT k) override { if (k == VK_ESCAPE || k == VK_RETURN || k == VK_F4) Cacher(); }
    void Somme(const wstring& d) { WIN32_FIND_DATAW f; HANDLE h_ = FindFirstFileExW((d + L"\\*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH); if (h_ == INVALID_HANDLE_VALUE) return; do { if (fini) break; if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..")) continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { nd++; if (!(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) Somme(d + L"\\" + f.cFileName); } else { nf++; t += (uint64_t)f.nFileSizeHigh << 32 | f.nFileSizeLow; } } while (FindNextFileW(h_, &f)); FindClose(h_); }
    void Lire() { GetFileAttributesExW(c.c_str(), GetFileExInfoStandard, &a); dos = a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY; if (!dos) { t = (uint64_t)a.nFileSizeHigh << 32 | a.nFileSizeLow; ComPtr<IShellItemImageFactory> f; HBITMAP b = nullptr; vector<uint32_t> px; int w, k; if (SUCCEEDED(SHCreateItemFromParsingName(c.c_str(), nullptr, IID_PPV_ARGS(&f))) && SUCCEEDED(f->GetImage({ 128, 128 }, SIIGBF_THUMBNAILONLY, &b)) && PixelsDe(b, px, w, k)) ic = BitmapDe(px.data(), w, k); if (b) DeleteObject(b); } }
    void Peindre(Toile& g) override {
        Rf p = Cadre(); g.Ombre(p, 26, 30, T.clair ? .22f : .5f); g.Plein(p, 26, T.fond); g.Contour(p, 26, T.trait); float x = p.left + 26, w = p.right - p.left - 52, y = p.top + 28; wstring n = NomDe(c), e; if (n.empty()) n = c; if (!dos) { size_t k = n.rfind(L'.'); if (k != wstring::npos) e = Bas(n.substr(k + 1)); }
        if (ic) g.ImageDans(ic.Get(), Boite(x, y, 64, 64), 1, 9); else if (dos) { if (c.size() <= 3) g.Disque(Boite(x, y, 64, 64)); else g.Dossier(Boite(x, y, 64, 64), EmblemeDossier(c)); } else g.Feuille(Boite(x, y, 64, 64), e); g.Texte(n, { x + 80, y + 6, x + w - 20, y + 36 }, 17, 650, T.texte); g.Texte(TypeDe(e, dos), { x + 80, y + 34, x + w, y + 58 }, 13.5f, 500, T.doux); y += 84;
        auto ligne = [&](const wchar_t* k, const wstring& v) { g.Plein({ x, y, x + w, y + 1 }, 0, T.trait); g.Texte(k, { x, y, x + 110, y + 40 }, 13, 500, T.doux); g.Texte(v, { x + 112, y, x + w, y + 40 }, 13, 550, T.texte); y += 40; };
        ligne(L"Emplacement", DossierDe(c).empty() ? c : DossierDe(c)); ligne(L"Taille", TailleTexte(t) + (dos && !fini ? L" ..." : L"")); if (dos) ligne(L"Contient", Format(L"%d fichiers, %d dossiers", (int)nf, (int)nd)); ligne(L"Créé", DateTexte(a.ftCreationTime)); ligne(L"Modifié", DateTexte(a.ftLastWriteTime)); g.Plein({ x, y, x + w, y + 1 }, 0, T.trait);
        auto oui = [&](int id, const wchar_t* k, DWORD m) { bool on = a.dwFileAttributes & m; g.Texte(k, { x, y, x + 240, y + 46 }, 13.5f, 550, T.texte); Inter(g, id, x + w - 46, y + 10, on, {}); Ajouter(id, Boite(x, y, w, 46), [this, m] { SetFileAttributesW(c.c_str(), a.dwFileAttributes ^ m); GetFileAttributesExW(c.c_str(), GetFileExInfoStandard, &a); Redessiner(); }); y += 46; }; if (!dos) oui(20, L"Lecture seule", FILE_ATTRIBUTE_READONLY); oui(21, L"Caché", FILE_ATTRIBUTE_HIDDEN); Croix(g, p);
    }
};
int Proprietes(const wstring& c) {
    if (!Existe(c)) return 1; static Prop p; p.c = c; while (p.c.size() > 3 && (p.c.back() == L'\\' || p.c.back() == L'.')) p.c.pop_back(); p.Lire(); p.Creer(WS_EX_APPWINDOW); p.Centrer(420, p.dos ? 392.f : 398.f); if (p.dos) { p.th = std::thread([] { p.Somme(p.c); p.fini = true; }); } else p.fini = true; p.Montrer(!g_essai); MSG m; SetTimer(nullptr, 0, 200, [](HWND, UINT, UINT_PTR i, DWORD) { p.Redessiner(); if (p.fini) KillTimer(nullptr, i); }); while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } return 0;
}
void PhotosDialogue(const wstring& d, const wstring& f) {
    { Dialogue q; q.ic = "corbeille"; q.titre = L"Supprimer définitivement ?"; q.texte = L"« Vacances 2026 » ne pourra pas être récupéré."; q.b = { L"Supprimer", L"Annuler" }; q.rouge = true; q.Centrer(384, q.Hauteur_()); q.Photo(d + L"\\question.png"); q.ic = "copier"; q.rouge = false; q.titre = L"3 noms existent déjà"; q.texte = L"Ils sont déjà dans « Documents »."; q.b = { L"Remplacer", L"Garder tout", L"Ignorer" }; q.Centrer(384, q.Hauteur_()); q.Photo(d + L"\\question-2.png"); }
    { Suivi_ s; s.part = .62f; s.nom = L"Film de vacances.mp4"; Progres p; p.s = &s; p.titre = L"Copie"; p.Centrer(430, 166); p.Photo(d + L"\\copie.png"); } { Prop p; p.c = f; p.Lire(); p.fini = true; p.Centrer(420, p.dos ? 392.f : 398.f); p.Photo(d + L"\\proprietes.png"); }
}
