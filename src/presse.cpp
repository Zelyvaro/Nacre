// Win + V et Win + . : historique du presse-papiers (en mémoire seulement, jamais sur le disque) et emojis.
#include "panneau.h"

static HWND g_avant = nullptr;                   // la fenêtre où l'on écrivait
static void Retenir() { HWND h = GetForegroundWindow(); wchar_t c[32] = L""; GetClassNameW(h, c, 32); if (wcsncmp(c, L"Nacre", 5)) g_avant = h; }
static void Envoyer(vector<INPUT> v) { if (!g_essai) SendInput((UINT)v.size(), v.data(), sizeof(INPUT)); }
static INPUT Frappe(WORD vk, WORD scan, DWORD f) { INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = vk; i.ki.wScan = scan; i.ki.dwFlags = f; return i; }
static void Revenir(Fn f) { if (IsWindow(g_avant)) SetForegroundWindow(g_avant); Plus_tard(90, std::move(f)); }

// ── Presse-papiers ──
struct Morceau { wstring texte; std::string png; ComPtr<ID2D1Bitmap> vue; int w = 0, h = 0; bool garde = false; };
static vector<Morceau> g_presse; static bool g_moi = false;
static std::string PngDe(vector<uint32_t>& px, int w, int h) {
    std::string r; ComPtr<IStream> s; ComPtr<IWICBitmapEncoder> e; ComPtr<IWICBitmapFrameEncode> f; ComPtr<IWICBitmap> b; if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &s))) return r; g_wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e); e->Initialize(s.Get(), WICBitmapEncoderNoCache); e->CreateNewFrame(&f, nullptr); f->Initialize(nullptr); f->SetSize(w, h);
    g_wic->CreateBitmapFromMemory(w, h, GUID_WICPixelFormat32bppPBGRA, w * 4, w * h * 4, (BYTE*)px.data(), &b); WICPixelFormatGUID p = GUID_WICPixelFormat32bppBGRA; f->SetPixelFormat(&p); if (FAILED(f->WriteSource(b.Get(), nullptr)) || FAILED(f->Commit()) || FAILED(e->Commit())) return r;
    HGLOBAL g; STATSTG t{}; s->Stat(&t, STATFLAG_NONAME); if (SUCCEEDED(GetHGlobalFromStream(s.Get(), &g))) { r.assign((char*)GlobalLock(g), (size_t)t.cbSize.QuadPart); GlobalUnlock(g); } return r;
}
static bool Interdit() {                         // les gestionnaires de mots de passe marquent ce qu'ils copient
    static UINT a = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing"), b = RegisterClipboardFormatW(L"Clipboard Viewer Ignore"), c = RegisterClipboardFormatW(L"CanIncludeInClipboardHistory");
    if (IsClipboardFormatAvailable(a) || IsClipboardFormatAvailable(b)) return true; if (HANDLE h = GetClipboardData(c)) if (auto p = (DWORD*)GlobalLock(h)) { DWORD v = *p; GlobalUnlock(h); return v == 0; } return false;
}
void PresseNoter() {
    if (!R.presse) { g_presse.clear(); return; } if (g_moi) { g_moi = false; return; }
    Plus_tard(120, [] {
        if (!OpenClipboard(g_noyau)) return; Morceau m;
        if (!Interdit()) {
            if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) { if (auto p = (const wchar_t*)GlobalLock(h)) { m.texte.assign(p, wcsnlen(p, std::min<size_t>(GlobalSize(h) / 2, 200000))); GlobalUnlock(h); } }
            else if (IsClipboardFormatAvailable(CF_BITMAP) && !IsClipboardFormatAvailable(CF_HDROP)) if (HANDLE b = GetClipboardData(CF_BITMAP)) {
                vector<uint32_t> px; if (PixelsDe((HBITMAP)b, px, m.w, m.h) && m.w * m.h < 24000000) { int k = std::max(1, std::max(m.w / 520, m.h / 260)), w = m.w / k, h = m.h / k; vector<uint32_t> v(w * h); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { uint32_t q[4]{}; for (int j = 0; j < k; j++) for (int i = 0; i < k; i++) { uint32_t z = px[(size_t)(y * k + j) * m.w + x * k + i]; for (int c = 0; c < 4; c++) q[c] += (z >> (8 * c)) & 255; } for (int c = 0; c < 4; c++) v[y * w + x] |= (q[c] / (k * k)) << (8 * c); } m.vue = BitmapDe(v.data(), w, h); m.png = PngDe(px, m.w, m.h); }
            }
        } CloseClipboard();
        bool vide = m.png.empty(); for (auto c : m.texte) if (c > 32) vide = false; if (vide) return;
        for (size_t i = 0; i < g_presse.size(); i++) if (g_presse[i].texte == m.texte && g_presse[i].png == m.png) { m.garde = g_presse[i].garde; g_presse.erase(g_presse.begin() + i); break; }
        g_presse.insert(g_presse.begin(), std::move(m)); int im = 0; for (size_t i = 0; i < g_presse.size();) { bool img = !g_presse[i].png.empty(); if (img) im++; if (!g_presse[i].garde && (i >= 30 || (img && im > 6))) g_presse.erase(g_presse.begin() + i); else i++; }
    });
}
static void Remettre(const Morceau& m) {
    g_moi = true; if (m.png.empty()) { CopierTexte(m.texte); return; }
    ComPtr<IWICStream> s; ComPtr<IWICBitmapDecoder> d; ComPtr<IWICBitmapFrameDecode> f; ComPtr<IWICFormatConverter> c; g_wic->CreateStream(&s); if (FAILED(s->InitializeFromMemory((BYTE*)m.png.data(), (DWORD)m.png.size())) || FAILED(g_wic->CreateDecoderFromStream(s.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &d)) || FAILED(d->GetFrame(0, &f))) return; g_wic->CreateFormatConverter(&c); c->Initialize(f.Get(), GUID_WICPixelFormat32bppBGR, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom);
    size_t n = (size_t)m.w * m.h * 4; HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + n); auto b = (BITMAPINFOHEADER*)GlobalLock(g); *b = { sizeof(BITMAPINFOHEADER), m.w, m.h, 1, 32 }; b->biSizeImage = (DWORD)n; vector<BYTE> px(n); c->CopyPixels(nullptr, m.w * 4, (UINT)n, px.data()); for (int y = 0; y < m.h; y++) memcpy((BYTE*)(b + 1) + (size_t)(m.h - 1 - y) * m.w * 4, px.data() + (size_t)y * m.w * 4, m.w * 4); GlobalUnlock(g);
    if (OpenClipboard(g_noyau)) { EmptyClipboard(); SetClipboardData(CF_DIB, g); CloseClipboard(); }
}
struct PresseV : Volet {
    float defile = 0, tout = 0; int cur = 0; const wchar_t* Nom() override { return L"Presse-papiers Nacre"; }
    void Go() { Retenir(); defile = 0; cur = 0; POINT p; GetCursorPos(&p); Poser(g_essai ? Moniteurs()[0].r.left + 260 : p.x, 380, g_presse.empty() ? 150.f : 480.f); anims.clear(); Montrer(!g_essai); }
    void Coller(int i) { if (i < 0 || i >= (int)g_presse.size()) return; Remettre(g_presse[i]); Cacher(); Revenir([] { Envoyer({ Frappe(VK_CONTROL, 0, 0), Frappe('V', 0, 0), Frappe('V', 0, KEYEVENTF_KEYUP), Frappe(VK_CONTROL, 0, KEYEVENTF_KEYUP) }); }); }
    void Touche(UINT k) override { int n = (int)g_presse.size(); if (k == VK_ESCAPE) Cacher(); else if (k == VK_RETURN) Coller(cur); else if (k == VK_DELETE && cur < n) { g_presse.erase(g_presse.begin() + cur); cur = std::max(0, std::min(cur, n - 2)); } else if (n && (k == VK_DOWN || k == VK_UP)) { cur = (cur + (k == VK_DOWN ? 1 : n - 1)) % n; float y = 0; for (int i = 0; i < cur; i++) y += Ht(i) + 8; float v = Ha() - 2 * MG - 74; defile = std::clamp(defile, y + Ht(cur) - v, y); defile = std::max(0.f, defile); } Redessiner(); }
    void Molette(float d) override { defile = std::clamp(defile - d * 80, 0.f, std::max(0.f, tout - (Ha() - 2 * MG - 74))); Redessiner(); }
    float Ht(int i) { return g_presse[i].png.empty() ? 66.f : 120.f; }
    void Peindre(Toile& g) override {
        Rf p{ MG, MG, L() - MG, Ha() - MG }; g.Panneau(p, 24); float x = p.left + 16, w = p.right - p.left - 32, y = p.top + 60; g.Texte(L"Presse-papiers", { x + 6, p.top + 12, x + w, p.top + 52 }, 16, 650, T.texte);
        if (g_presse.empty()) { g.Icone("coller", (p.left + p.right) / 2, p.top + 84, 26, T.doux); g.Texte(L"Vide", { x, p.top + 98, x + w, p.top + 126 }, 13.5f, 500, T.doux, Centre); return; }
        float tw = g.Largeur(L"Tout effacer", 13, 600) + 20; Rf te = Boite(x + w - tw, p.top + 17, tw, 30); g.Plein(te, 10, Fondu(T.plein, Sur(1))); g.Texte(L"Tout effacer", te, 13, 600, T.doux, Centre); Ajouter(1, te, [this] { g_presse.erase(std::remove_if(g_presse.begin(), g_presse.end(), [](auto& m) { return !m.garde; }), g_presse.end()); cur = 0; defile = 0; Redessiner(); });
        g.Decouper({ p.left, y - 4, p.right, p.bottom - 12 }); float d = y - defile; tout = 0;
        for (int i = 0; i < (int)g_presse.size(); i++) {
            auto& m = g_presse[i]; float ht = Ht(i); Rf r = Boite(x, d, w, ht); tout += ht + 8; d += ht + 8; if (r.bottom < y || r.top > p.bottom) continue; bool la = survol == 100 + i * 3 || survol == 101 + i * 3 || survol == 102 + i * 3; float s = Anim(100 + i * 3, la || cur == i ? 1.f : 0.f);
            g.Plein(r, 15, T.carte); g.Plein(r, 15, Fondu(T.plein, s)); if (cur == i) g.NacreContour(r, 15, .8f); else g.Contour(r, 15, T.trait);
            if (m.vue) g.ImageDans(m.vue.Get(), { r.left + 10, r.top + 10, r.right - 46, r.bottom - 10 }, 1, 8); else { wstring t = m.texte.substr(0, 300); size_t a = t.find_first_not_of(L" \t\r\n"); if (a != wstring::npos) t.erase(0, a); g.Decouper({ r.left, r.top, r.right, r.bottom - 8 }); g.Texte(t, { r.left + 14, r.top + 12, r.right - 46, r.bottom - 10 }, 13, 500, T.texte, Gauche, true); g.FinDecouper(); }
            Ajouter(100 + i * 3, { r.left, std::max(r.top, y), r.right, std::min(r.bottom, p.bottom - 12) }, [this, i] { Coller(i); });
            if (la || m.garde) { Rf e = Boite(r.right - 36, r.top + 7, 26, 24); g.Icone("epingle", r.right - 23, r.top + 19, 15, m.garde ? T.acc[1] : T.doux); Ajouter(101 + i * 3, e, [this, i] { g_presse[i].garde = !g_presse[i].garde; Redessiner(); }); }
            if (la) { g.Icone("croix", r.right - 23, r.top + 45, 14, T.doux); Ajouter(102 + i * 3, Boite(r.right - 36, r.top + 33, 26, 24), [this, i] { g_presse.erase(g_presse.begin() + i); Redessiner(); }); }
        } g.FinDecouper();
    }
};
void PresseBasculer() { auto v = Unique<PresseV>(); if (v->visible) v->Cacher(); else { FermerPanneaux(v); v->Go(); } }
void PresseDebut(HWND h) { if (!g_essai) AddClipboardFormatListener(h); }

// ── Emojis ──
struct Emo { const wchar_t* e; const wchar_t* m; };
static const Emo EMOS[] = {
#include "emojis.inc"
};
static const wchar_t* RECENTS = L"Software\\Nacre";
struct EmojiV : Volet {
    Champ q; float defile = 0, tout = 0; vector<int> res; const wchar_t* Nom() override { return L"Emojis Nacre"; }
    void Filtrer() {
        res.clear(); wstring t = SansAccent(q.t); int n = (int)std::size(EMOS); defile = 0;
        if (t.empty()) { for (auto& r : Couper(RegLire(HKEY_CURRENT_USER, RECENTS, L"Emojis"), L' ')) for (int i = 0; i < n; i++) if (r == EMOS[i].e) res.push_back(i); if (res.size() > 9) res.resize(9); while (res.size() % 9) res.push_back(-1); for (int i = 0; i < n; i++) res.push_back(i); }
        else for (int i = 0; i < n; i++) { bool ok = true; wstring m = SansAccent(EMOS[i].m); for (auto& k : Couper(t, L' ')) if (m.find(k) == wstring::npos) ok = false; if (ok) res.push_back(i); }
        if (!t.empty()) std::stable_partition(res.begin(), res.end(), [&](int i) { return SansAccent(EMOS[i].m).rfind(t, 0) == 0; });
        if (!t.empty()) std::stable_partition(res.begin(), res.end(), [&](int i) { return (SansAccent(EMOS[i].m) + L" ").rfind(t + L" ", 0) == 0; });   // le mot principal d'abord
    }
    void Go() { Retenir(); q.Mettre(L""); Filtrer(); POINT p; GetCursorPos(&p); Poser(g_essai ? Moniteurs()[0].r.left + 260 : p.x, 436, 440); anims.clear(); Montrer(!g_essai); }
    void Mettre(int i) {
        wstring e = EMOS[i].e, r = e; int n = 1; for (auto& x : Couper(RegLire(HKEY_CURRENT_USER, RECENTS, L"Emojis"), L' ')) if (!x.empty() && x != e && n < 9) { r += L" " + x; n++; } if (!g_essai) RegEcrire(HKEY_CURRENT_USER, RECENTS, L"Emojis", r);
        Cacher(); Revenir([e] { vector<INPUT> v; for (wchar_t c : e) { v.push_back(Frappe(0, c, KEYEVENTF_UNICODE)); v.push_back(Frappe(0, c, KEYEVENTF_UNICODE | KEYEVENTF_KEYUP)); } Envoyer(v); });
    }
    void Touche(UINT k) override { if (k == VK_ESCAPE) Cacher(); else if (k == VK_RETURN) { for (int i : res) if (i >= 0) { Mettre(i); return; } } else if (q.Touche(k)) { Filtrer(); Redessiner(); } }
    void Car(wchar_t c) override { if (q.Car(c)) { Filtrer(); Redessiner(); } }
    void Molette(float d) override { defile = std::clamp(defile - d * 92, 0.f, std::max(0.f, tout - (Ha() - 2 * MG - 78))); Redessiner(); }
    void Peindre(Toile& g) override {
        Rf p{ MG, MG, L() - MG, Ha() - MG }; g.Panneau(p, 24); float x = p.left + 16, w = p.right - p.left - 32; Rf c = Boite(x, p.top + 16, w, 42); g.Plein(c, 14, T.carte); g.Contour(c, 14, T.trait); g.Icone("chercher", x + 22, p.top + 37, 16, T.doux); q.Peindre(g, { x + 42, c.top, c.right - 12, c.bottom }, 14, 500, true, L"Chercher un emoji");
        float y = p.top + 68, k = w / 9; tout = ((res.size() + 8) / 9) * k; g.Decouper({ p.left, y, p.right, p.bottom - 10 });
        for (int j = 0; j < (int)res.size(); j++) { if (res[j] < 0) continue; Rf r = Boite(x + (j % 9) * k, y + (j / 9) * k - defile, k, k); if (r.bottom < y || r.top > p.bottom) continue; float s = Sur(10 + j); g.Plein({ r.left + 2, r.top + 2, r.right - 2, r.bottom - 2 }, 12, Fondu(T.plein, s)); g.Texte(EMOS[res[j]].e, r, 24 + s * 2, 0, T.texte, Centre); int i = res[j]; Ajouter(10 + j, { r.left, std::max(r.top, y), r.right, std::min(r.bottom, p.bottom - 10) }, [this, i] { Mettre(i); }); }
        g.FinDecouper(); if (res.empty()) g.Texte(L"Aucun emoji", { x, y, x + w, p.bottom }, 14, 500, T.doux, Centre);
    }
};
// La police des emojis en couleur prend 46 Mo et ne les rend jamais : le panneau vit dans un processus court.
void EmojisBasculer() {
    HWND v = FindWindowW(L"Nacre.Surface", L"Emojis Nacre"); if (v && IsWindowVisible(v)) { PostMessageW(v, WM_KEYDOWN, VK_ESCAPE, 0); return; }
    Retenir(); FermerPanneaux(); Outil(Format(L"--emojis %llu", (unsigned long long)(ULONG_PTR)g_avant));
}
int FenetreEmojis(HWND avant) {
    Fil(); g_avant = avant; struct Seul : EmojiV { void Ferme() override { Plus_tard(700, [] { PostQuitMessage(0); }); } } v; v.Creer(WS_EX_TOOLWINDOW); v.Go();
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } return 0;
}
void PhotosPresse(const wstring& d) {
    Morceau a; a.texte = L"https://github.com/Zelyvaro/Nacre"; a.garde = true; Morceau b; b.texte = L"Une phrase un peu plus longue, copiée depuis une page, qui passe sur deux lignes sans déborder du cadre."; Morceau c; c.texte = L"192.168.1.20"; vector<uint32_t> px(320 * 180); for (int i = 0; i < 320 * 180; i++) px[i] = 0xFF000000 | (i % 320 * 255 / 320) << 16 | (i / 320 * 255 / 180) << 8 | 0xC0; c.png = ""; Morceau i; i.png = "x"; i.vue = BitmapDe(px.data(), 320, 180); i.w = 320; i.h = 180;
    g_presse = { b, i, a, c }; { PresseV v; v.Poser(Moniteurs()[0].r.left + 260, 380, 480); v.Photo(d + L"\\presse.png"); } { EmojiV v; v.Filtrer(); v.Poser(Moniteurs()[0].r.left + 260, 436, 440); v.Photo(d + L"\\emojis.png"); } g_presse.clear();
}
