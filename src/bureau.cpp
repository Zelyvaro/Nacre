// Le bureau : fond d'écran (fichier brut projeté en mémoire, donc presque gratuit) et icônes.
#include "pochettes.h"
#include "fonds.h"
#include "applis.h"
#include <shlobj.h>
#include <array>
#include <shlwapi.h>
#include <windowsx.h>

struct Elem { wstring chemin, nom, source; int ecran = 0, col = -1, lig = -1; bool sel = false, poch = false, grande = false; int teinte = 0; vector<wstring> dedans; };
static HWND g_bureau = nullptr; static vector<Elem> g_el; static vector<Moniteur> g_mon; static RECT g_tout;
struct Fond { HANDLE f = nullptr, map = nullptr; HBITMAP bmp = nullptr; uint32_t* px = nullptr; };
static vector<Fond> g_fonds; static HDC g_dcf = nullptr;
static bool g_rect = false, g_presse = false; static POINT g_a, g_b; static int g_vise = -1; static vector<HWND> g_reduites; static IDataObject* g_tire = nullptr;
static constexpr float CL = 96, CH = 104, MARGE = 10;
static std::map<wstring, std::pair<int, POINT>> g_vers;      // places demandées pour des icônes qui vont apparaître
struct Attente { wstring nom, cle; ULONGLONG fin; }; static vector<Attente> g_attend;   // fichiers en route vers un dossier
static int g_cib = -1, g_viseI = -1; static float g_cibT = 0; static double g_cibDep = 0, g_cibDer = 0;   // icône visée pendant un glisser
static struct { wstring cle, membre; } g_sortie;             // icône tirée hors d'un dossier
struct Pose { int i, ec, c, l, t; }; static vector<Pose> g_poses; static int g_tenue = -1;      // où iront les icônes tenues, et celle qu'on a prise
static bool Recoit(const Elem& e); static int Tl(const Elem& e) { return e.grande ? 2 : 1; }
static Rf Tuile(const Elem& e) { return e.grande ? Boite(CL - 79, 10, 158, 158) : Boite(CL / 2 - 28, 3, 56, 56); }
// jusqu'à 4 icônes : deux colonnes et des icônes plus grandes ; les rangées vides ne comptent pas
static Rf MiniGrand(int i, int n) { int k = n <= 4 ? 2 : 3, rangs = std::min(k, (n + k - 1) / k); float t = k == 2 ? 58.f : 40.f, e = k == 2 ? 10.f : 5.f, l = k * (t + e) - e, h = rangs * (t + e) - e; return Boite(CL - l / 2 + (i % k) * (t + e), 89 - h / 2 + (i / k) * (t + e), t, t); }

static vector<wstring> Dossiers() { vector<wstring> v; for (auto id : { FOLDERID_Desktop, FOLDERID_PublicDesktop }) { PWSTR p = nullptr; if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) v.push_back(p); CoTaskMemFree(p); } return v; }
static RECT Case(const Elem& e) {
    const Moniteur& m = g_mon[std::min((size_t)e.ecran, g_mon.size() - 1)]; int x = m.r.left + (int)((MARGE + e.col * CL) * m.ech) - g_tout.left, y = m.r.top + (int)((MARGE + e.lig * CH) * m.ech) - g_tout.top;
    int t = Tl(e); return { x, y, x + (int)(CL * t * m.ech), y + (int)(CH * t * m.ech) };
}
static void Grille(int ec, int& c, int& l) { auto& m = g_mon[ec]; c = std::max(1, (int)(((m.r.right - m.r.left) / m.ech - 2 * MARGE) / CL)); l = std::max(1, (int)(((m.r.bottom - m.r.top) / m.ech - 2 * MARGE - R.taille) / CH)); }
static bool Libre(int ec, int c, int l, int t, const Elem* sauf = nullptr) {
    int nc, nl; Grille(ec, nc, nl); if (c < 0 || l < 0 || c + t > nc || l + t > nl) return false;
    for (auto& e : g_el) if (&e != sauf && e.ecran == ec && e.col >= 0 && c < e.col + Tl(e) && e.col < c + t && l < e.lig + Tl(e) && e.lig < l + t) return false; return true;
}
static void Placer(Elem& e) {
    for (int ec = 0; ec < (int)g_mon.size(); ec++) { int c, l; Grille(ec, c, l); for (int x = 0; x < c; x++) for (int y = 0; y < l; y++) if (Libre(ec, x, y, Tl(e), &e)) { e.ecran = ec; e.col = x; e.lig = y; return; } }
    e.ecran = e.col = e.lig = 0;
}
// au plus près de la case demandée ; à distance égale, en dessous puis à droite
static void Caser(Elem& e, int ec, int c, int l) { int nc, nl; Grille(ec, nc, nl); c = std::clamp(c, 0, std::max(0, nc - Tl(e))); l = std::clamp(l, 0, std::max(0, nl - Tl(e))); int bc = -1, bl = 0; float bd = 1e9f; for (int x = 0; x < nc; x++) for (int y = 0; y < nl; y++) { float dx = (float)(x - c), dy = (float)(y - l), d = dx * dx + dy * dy * 1.1f + (dy < 0 ? .3f : 0) + (dx < 0 ? .2f : 0) - (dy > 0 && !dx ? .15f : 0); if (d < bd && Libre(ec, x, y, Tl(e), &e)) { bd = d; bc = x; bl = y; } } if (bc >= 0) { e.ecran = ec; e.col = bc; e.lig = bl; } else Placer(e); }
static bool CaseEcran(POINT q, int& ec, int& c, int& l) { ec = -1; for (int i = 0; i < (int)g_mon.size(); i++) if (PtInRect(&g_mon[i].r, q)) ec = i; if (ec < 0) return false; auto& m = g_mon[ec]; int nc, nl; Grille(ec, nc, nl); c = std::clamp((int)(((q.x - m.r.left) / m.ech - MARGE) / CL), 0, nc - 1); l = std::clamp((int)(((q.y - m.r.top) / m.ech - MARGE) / CH), 0, nl - 1); return true; }
static void Garder() { wstring s; for (auto& e : g_el) s += e.chemin + Format(L"\t%d\t%d\t%d\n", e.ecran, e.col, e.lig); EcrireFichier(Donnees() + L"\\bureau.txt", Utf8(s)); }
void BureauRelire() {
    if (!g_bureau) return; ULONGLONG t0 = GetTickCount64(); for (size_t i = 0; i < g_attend.size();) { wstring f = Dossiers()[0] + L"\\" + g_attend[i].nom, k = g_attend[i].cle; if (Existe(f)) { g_attend.erase(g_attend.begin() + i); PochetteReunir(L'b', k, { f }); } else if (t0 > g_attend[i].fin) g_attend.erase(g_attend.begin() + i); else i++; }
    std::map<wstring, std::array<int, 3>> pl; std::map<wstring, bool> sel; for (auto& e : g_el) sel[e.chemin] = e.sel;
    for (auto& l : Couper(Utf16(LireFichier(Donnees() + L"\\bureau.txt")), L'\n')) { auto c = Couper(l, L'\t'); if (c.size() == 4) pl[c[0]] = { _wtoi(c[1].c_str()), _wtoi(c[2].c_str()), _wtoi(c[3].c_str()) }; }
    vector<Elem> v; v.push_back({ L"::{645FF040-5081-101B-9F08-00AA002F954E}", L"Corbeille", L"::{645FF040-5081-101B-9F08-00AA002F954E}" });
    for (auto& d : Dossiers()) {
        WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue;
        do { if (f.cFileName[0] == L'.' && (!f.cFileName[1] || (f.cFileName[1] == L'.' && !f.cFileName[2])) || (f.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))) continue;
            wstring n = f.cFileName, b = Bas(n), c = d + L"\\" + n; for (auto x : { L".lnk", L".url" }) if (b.size() > 4 && b.substr(b.size() - 4) == x) n.resize(n.size() - 4); v.push_back({ c, n, c }); } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    std::sort(v.begin() + 1, v.end(), [](auto& a, auto& b) { return StrCmpLogicalW(a.nom.c_str(), b.nom.c_str()) < 0; });
    std::function<vector<wstring>(const Pochette&)> prendre = [&](const Pochette& p) {      // les fichiers rangés, à tous les étages, quittent le bureau
        vector<wstring> o; for (auto& c : p.cles) { if (auto q = PochetteDe(c)) { if (!prendre(*q).empty()) o.push_back(c); continue; } auto i = std::find_if(v.begin(), v.end(), [&](auto& x) { return !_wcsicmp(x.chemin.c_str(), c.c_str()); }); if (i != v.end()) { o.push_back(i->chemin); v.erase(i); } } return o;
    };
    vector<Elem> po; for (auto& p : g_poch) if (p.lieu == L'b' && !PochetteParent(p.Cle())) {
        Elem e; e.chemin = p.Cle(); e.nom = p.nom; e.poch = true; e.grande = p.grande; e.teinte = p.teinte;
        e.dedans = prendre(p); if (!e.dedans.empty()) po.push_back(std::move(e));
    }
    v.insert(v.begin() + 1, po.begin(), po.end()); g_el.swap(v); g_vise = g_cib = g_viseI = -1;
    for (auto& e : g_el) { e.sel = sel[e.chemin]; auto i = pl.find(e.chemin); if (i != pl.end()) { int ec = i->second[0]; if (ec < (int)g_mon.size() && ec >= 0) { if (Libre(ec, i->second[1], i->second[2], Tl(e), &e)) { e.ecran = ec; e.col = i->second[1]; e.lig = i->second[2]; } } } }
    // un dossier tout neuf prend la place de sa première icône
    for (auto& e : g_el) if (e.poch && e.col < 0 && !g_vers.count(e.chemin)) for (auto& c : e.dedans) { auto i = pl.find(c); if (i != pl.end() && i->second[0] >= 0) { g_vers[e.chemin] = { i->second[0], { i->second[1], i->second[2] } }; break; } }
    for (auto& e : g_el) if (e.col < 0) { auto i = g_vers.find(e.chemin); if (i != g_vers.end() && i->second.first < (int)g_mon.size()) Caser(e, i->second.first, i->second.second.x, i->second.second.y); } g_vers.clear();
    for (auto& e : g_el) if (e.col < 0) Placer(e); Garder(); InvalidateRect(g_bureau, nullptr, FALSE);
}

// ── Fond ──
static wstring CheminFond(int i) { auto& m = g_mon[i]; wstring c = FondDe(m); if (FondEtendu(c)) { RECT t = ToutEcran(); c += Format(L"|%d,%d,%d,%d", m.r.left - t.left, m.r.top - t.top, t.right - t.left, t.bottom - t.top); } if (c == L"windows") { wchar_t b[MAX_PATH] = L""; SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, b, 0); c += b; WIN32_FILE_ATTRIBUTE_DATA a{}; GetFileAttributesExW(b, GetFileExInfoStandard, &a); c += Format(L"%u", a.ftLastWriteTime.dwLowDateTime); }
    return Donnees() + Format(L"\\fonds\\%016llx-%dx%d.bgra", Empreinte(c), m.r.right - m.r.left, m.r.bottom - m.r.top); }
static bool Charger(int i) {
    auto& m = g_mon[i]; int w = m.r.right - m.r.left, h = m.r.bottom - m.r.top; Fond& f = g_fonds[i]; if (f.bmp) return true;
    f.f = CreateFileW(CheminFond(i).c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (f.f == INVALID_HANDLE_VALUE) { f.f = nullptr; return false; }
    LARGE_INTEGER t{}; GetFileSizeEx(f.f, &t); if (t.QuadPart != (LONGLONG)w * h * 4) { CloseHandle(f.f); f.f = nullptr; return false; }
    f.map = CreateFileMappingW(f.f, nullptr, PAGE_READWRITE, 0, 0, nullptr); BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32 }; void* p; if (f.map) f.bmp = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &p, f.map, 0); f.px = f.bmp ? (uint32_t*)p : nullptr; if (!f.bmp) Journal(L"fond : projection refusée (%u)", GetLastError()); return f.bmp != nullptr;
}
static void Fonds() {
    for (auto& f : g_fonds) { if (f.bmp) DeleteObject(f.bmp); if (f.map) CloseHandle(f.map); if (f.f) CloseHandle(f.f); } g_fonds.assign(g_mon.size(), {});
    vector<wstring> faits; RECT t = ToutEcran(); for (int i = 0; i < (int)g_mon.size(); i++) if (!Charger(i)) {
        auto& m = g_mon[i]; wstring s = CheminFond(i); if (std::find(faits.begin(), faits.end(), s) != faits.end()) continue; faits.push_back(s);   // deux écrans, même image : une seule préparation
        HANDLE p = Lancer(L"--fond \"" + FondDe(m) + L"\"" + Format(L" %d %d ", m.r.right - m.r.left, m.r.bottom - m.r.top) + L"\"" + s + L"\"" + Format(L" %d %d %d %d", m.r.left - t.left, m.r.top - t.top, t.right - t.left, t.bottom - t.top));
        if (p) std::thread([p] { WaitForSingleObject(p, 60000); CloseHandle(p); DansInterface([] { for (int i = 0; i < (int)g_mon.size(); i++) Charger(i); InvalidateRect(g_bureau, nullptr, FALSE); }); }).detach();
    }
}

// Le fond d'un écran, très flouté et assombri, en tout petit : étiré, il couvre l'écran d'arrêt
ComPtr<ID2D1Bitmap> BureauFlou(const Moniteur& m, float sombre) {
    constexpr int A = 96, B = 54; float v[B][A][3]{}; const uint32_t* px = nullptr; for (int i = 0; i < (int)g_mon.size() && i < (int)g_fonds.size(); i++) if (EqualRect(&g_mon[i].r, &m.r)) px = g_fonds[i].px;
    int W = m.r.right - m.r.left, H = m.r.bottom - m.r.top; float s[3] = { 19, 14, 12 };
    if (px) { for (int j = 0; j < B; j++) for (int i = 0; i < A; i++) { for (int k = 0; k < 64; k++) { uint32_t q = px[(size_t)std::min(H - 1, (j * 8 + k / 8) * H / (B * 8)) * W + std::min(W - 1, (i * 8 + k % 8) * W / (A * 8))]; for (int c = 0; c < 3; c++) v[j][i][c] += ((q >> (8 * c)) & 255) / 64.f; } }
        for (int tour = 0; tour < 3; tour++) { static float t[B][A][3]; for (int sens = 0; sens < 2; sens++) { for (int j = 0; j < B; j++) for (int i = 0; i < A; i++) for (int c = 0; c < 3; c++) { float x = 0; for (int d = -2; d <= 2; d++) x += sens ? v[std::clamp(j + d, 0, B - 1)][i][c] : v[j][std::clamp(i + d, 0, A - 1)][c]; t[j][i][c] = x / 5; } memcpy(v, t, sizeof v); } } }
    vector<uint32_t> o(A * B); for (int j = 0; j < B; j++) for (int i = 0; i < A; i++) { uint32_t q = 0xFF000000; for (int c = 0; c < 3; c++) q |= (uint32_t)std::clamp(v[j][i][c] * (1 - sombre) + s[c] * sombre + .5f, 0.f, 255.f) << (8 * c); o[j * A + i] = q; } return BitmapDe(o.data(), A, B);
}

// ── Dessin ──
ID2D1DCRenderTarget* RenduBrut();
// Verre dépoli : le fond d'écran sous la tuile, moyenné en 12 x 12 puis étiré
static void Verre(Toile& g, const Elem& e, Rf r, float ray, float a) {
    size_t mi = std::min((size_t)e.ecran, g_mon.size() - 1); auto& m = g_mon[mi]; auto px = g_fonds[mi].px; int W = m.r.right - m.r.left, H = m.r.bottom - m.r.top; if (!px || a <= .01f) return; RECT c = Case(e); float w = (r.right - r.left) * m.ech, x0 = c.left + g_tout.left - m.r.left + r.left * m.ech - w * .15f, y0 = c.top + g_tout.top - m.r.top + r.top * m.ech - w * .15f, p = w * 1.3f / 48; uint32_t v[144];
    for (int j = 0; j < 12; j++) for (int i = 0; i < 12; i++) { unsigned s[3]{}; for (int k = 0; k < 16; k++) { int x = std::clamp((int)(x0 + (i * 4 + k % 4) * p), 0, W - 1), y = std::clamp((int)(y0 + (j * 4 + k / 4) * p), 0, H - 1); uint32_t q = px[(size_t)y * W + x]; for (int b = 0; b < 3; b++) s[b] += (q >> (8 * b)) & 255; } v[j * 12 + i] = 0xFF000000 | (s[2] / 16) << 16 | (s[1] / 16) << 8 | s[0] / 16; }
    auto b = BitmapDe(v, 12, 12); if (!b) return; ComPtr<ID2D1BitmapBrush> br; g.rt->CreateBitmapBrush(b.Get(), D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR), &br); if (!br) return; float k = (r.right - r.left) / 12; br->SetTransform(D2D1::Matrix3x2F::Scale(k, k) * D2D1::Matrix3x2F::Translation(r.left, r.top)); br->SetOpacity(a); g.rt->FillRoundedRectangle({ r, ray, ray }, br.Get());
}
static Rf Gonfler(Rf r, float z) { float cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2; return { cx + (r.left - cx) * z, cy + (r.top - cy) * z, cx + (r.right - cx) * z, cy + (r.bottom - cy) * z }; }
static void DessinerPochette(Toile& g, const Elem& e, bool vise, float cib) {
    Rf r = Gonfler(Tuile(e), 1 + (e.grande ? .03f : .09f) * cib + (vise && !e.grande ? .05f : 0)); float ray = e.grande ? 30.f : (r.right - r.left) * .29f; g.Ombre(r, ray, e.grande ? 10.f : 6.f, .16f); Verre(g, e, r, ray, 1);
    if (!e.grande) { PeindrePochette(g, r, e.dedans, e.teinte, true, 1, vise ? 1.f : cib); if (cib > .01f) g.NacreContour(r, ray, cib, 1.6f); return; }
    Coul x, y; TeinteDe(e.teinte, x, y); g.Plein(r, ray, C(0xFFFFFF, .13f)); if (e.teinte) g.Degrade2(r, ray, Fondu(x, .45f), Fondu(y, .26f)); g.Contour(r, ray, C(0xFFFFFF, .28f)); if (cib > .01f) g.NacreContour(r, ray, cib, 1.8f);
    int n = (int)e.dedans.size(), vus = n > 9 ? 8 : n; for (int i = 0; i < vus; i++) { bool la = vise && g_viseI == i; Rf q = Gonfler(MiniGrand(i, n), la ? 1.08f : 1); if (la) g.Plein(Gonfler(MiniGrand(i, n), 1.14f), n <= 4 ? 18.f : 13.f, C(0xFFFFFF, .14f)); if (!PeindreMembre(g, e.dedans[i], q, true)) g.Icone("appli", (q.left + q.right) / 2, (q.top + q.bottom) / 2, 28, C(0xFFFFFF, .5f)); }
    if (n > 9) { Rf q = MiniGrand(8, 9); if (vise && g_viseI == 8) q = Gonfler(q, 1.08f); g.Plein(q, 12, C(0xFFFFFF, .14f)); for (int i = 0; i < std::min(4, n - 8); i++) PeindreMembre(g, e.dedans[8 + i], MiniDe(q, i, 2), true); }
}
static void Dessiner(HDC dc, RECT z) {
    int w = z.right - z.left, h = z.bottom - z.top; if (w <= 0 || h <= 0) return; HDC md = CreateCompatibleDC(dc); BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32 }; void* px;
    HBITMAP b = CreateDIBSection(md, &bi, DIB_RGB_COLORS, &px, nullptr, 0); HGDIOBJ v = SelectObject(md, b); if (!g_dcf) g_dcf = CreateCompatibleDC(dc);
    for (size_t i = 0; i < g_mon.size(); i++) { RECT m = g_mon[i].r, x; OffsetRect(&m, -g_tout.left, -g_tout.top); if (!g_fonds[i].bmp || !IntersectRect(&x, &m, &z)) continue; HGDIOBJ o = SelectObject(g_dcf, g_fonds[i].bmp); BitBlt(md, x.left - z.left, x.top - z.top, x.right - x.left, x.bottom - x.top, g_dcf, x.left - m.left, x.top - m.top, SRCCOPY); SelectObject(g_dcf, o); }
    auto rt = RenduBrut(); RECT r{ 0, 0, w, h }; rt->BindDC(md, &r); rt->BeginDraw(); rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); Toile g{ rt };
    if (R.icones) for (int i = 0; i < (int)g_el.size(); i++) {
        auto& e = g_el[i]; RECT c = Case(e), x; if (!IntersectRect(&x, &c, &z)) continue; float k = g_mon[std::min((size_t)e.ecran, g_mon.size() - 1)].ech; rt->SetTransform(D2D1::Matrix3x2F::Scale(k, k) * D2D1::Matrix3x2F::Translation((float)(c.left - z.left), (float)(c.top - z.top)));
        float ew = CL * Tl(e), eh = CH * Tl(e), cib = i == g_cib ? g_cibT : 0; if (e.sel) { g.Plein({ 3, 2, ew - 3, eh - 4 }, 14, C(0xFFFFFF, .16f)); g.Contour({ 3, 2, ew - 3, eh - 4 }, 14, C(0xFFFFFF, .22f)); } else if (i == g_vise && !e.poch) g.Plein({ 3, 2, CL - 3, CH - 4 }, 14, C(0xFFFFFF, .09f));
        Rf ic = Boite(CL / 2 - 23, 11, 46, 46); if (e.poch) DessinerPochette(g, e, i == g_vise, cib);
        else { if (cib > .01f && (!g_tire || Recoit(e))) { g.Plein({ 3, 2, ew - 3, eh - 4 }, 16, C(0xFFFFFF, .14f * cib)); g.NacreContour({ 3, 2, ew - 3, eh - 4 }, 16, cib, 1.8f); ic = Gonfler(ic, 1 + .2f * cib); } else if (cib > .01f) { Rf t = Gonfler(Boite(CL / 2 - 28, 3, 56, 56), .74f + .36f * cib); float ray = (t.right - t.left) * .29f; Verre(g, e, t, ray, cib); g.Plein(t, ray, C(0xFFFFFF, .16f * cib)); g.NacreContour(t, ray, cib, 1.6f); Rf v = MiniDe(t, 0, 2); ic = { ic.left + (v.left - ic.left) * cib, ic.top + (v.top - ic.top) * cib, ic.right + (v.right - ic.right) * cib, ic.bottom + (v.bottom - ic.bottom) * cib }; }
            if (g.App(e.source, ic)) {} else g.Icone("appli", CL / 2, 34, 34, C(0xFFFFFF, .5f)); }
        float ny = e.grande ? 172.f : 61.f, eb = e.grande ? 192.f : eh - 8; for (auto o : { 1.f, 2.f }) g.Texte(e.nom, { 6, ny + o, ew - 6, eb + o }, 12, e.poch ? 600 : 500, C(0, .45f), Centre, !e.grande); g.Texte(e.nom, { 6, ny, ew - 6, eb }, 12, e.poch ? 600 : 500, C(0xFFFFFF), Centre, !e.grande);
    }
    for (auto& a : g_poses) { Elem e; e.ecran = a.ec; e.col = a.c; e.lig = a.l; e.grande = a.t == 2; RECT c = Case(e), x; if (!IntersectRect(&x, &c, &z)) continue; float k = g_mon[a.ec].ech; rt->SetTransform(D2D1::Matrix3x2F::Scale(k, k) * D2D1::Matrix3x2F::Translation((float)(c.left - z.left), (float)(c.top - z.top))); Rf q{ 5, 4, CL * a.t - 5, CH * a.t - 6 }; g.Plein(q, 16, C(0xFFFFFF, .12f)); g.NacreContour(q, 16, .95f, 1.6f); }
    if (g_rect) { rt->SetTransform(D2D1::Matrix3x2F::Identity()); Rf q{ (float)std::min(g_a.x, g_b.x) - z.left, (float)std::min(g_a.y, g_b.y) - z.top, (float)std::max(g_a.x, g_b.x) - z.left, (float)std::max(g_a.y, g_b.y) - z.top }; g.Plein(q, 8, C(0xFFFFFF, .10f)); g.NacreContour(q, 8, .9f); }
    rt->EndDraw(); GdiFlush(); BitBlt(dc, z.left, z.top, w, h, md, 0, 0, SRCCOPY); SelectObject(md, v); DeleteObject(b); DeleteDC(md);
}
static int Sous(POINT p) { if (R.icones) for (int i = 0; i < (int)g_el.size(); i++) { RECT c = Case(g_el[i]); InflateRect(&c, -4, -4); if (PtInRect(&c, p)) return i; } return -1; }
static void Redes(int i) { if (i >= 0 && i < (int)g_el.size()) { RECT c = Case(g_el[i]); InvalidateRect(g_bureau, &c, FALSE); } }
static void Deselect() { for (auto& e : g_el) e.sel = false; InvalidateRect(g_bureau, nullptr, FALSE); }
static int Dedans(const Elem& e, POINT p) { if (!e.grande) return -1; RECT c = Case(e); float k = g_mon[std::min((size_t)e.ecran, g_mon.size() - 1)].ech, x = (p.x - c.left) / k, y = (p.y - c.top) / k; for (int i = 0; i < std::min((int)e.dedans.size(), 9); i++) { Rf r = MiniGrand(i, (int)e.dedans.size()); if (x >= r.left - 2 && x < r.right + 2 && y >= r.top - 2 && y < r.bottom + 2) return i; } return -1; }
static RECT TuileEcran(const Elem& e, int di = -1) { RECT c = Case(e); float k = g_mon[std::min((size_t)e.ecran, g_mon.size() - 1)].ech; Rf t = di < 0 ? Tuile(e) : MiniGrand(di, (int)e.dedans.size()); return { g_tout.left + c.left + (int)(t.left * k), g_tout.top + c.top + (int)(t.top * k), g_tout.left + c.left + (int)(t.right * k), g_tout.top + c.top + (int)(t.bottom * k) }; }
static bool Choix() { for (auto& e : g_el) if (e.sel && !e.poch) return true; return false; }
static wstring Liste() { wstring s; for (auto& e : g_el) if (e.sel && !e.poch) s += e.chemin + L"\n"; wstring f = Donnees() + Format(L"\\liste-%llu.txt", GetTickCount64()); EcrireFichier(f, Utf8(s)); return L"\"" + f + L"\""; }

// ── Glisser-déposer ──
// Le groupe tenu garde sa forme : la case de l'icône prise décide, les autres suivent avec leurs écarts d'origine.
static vector<Pose> Disposer(POINT q) {
    vector<Pose> v; if (g_tenue < 0 || g_tenue >= (int)g_el.size()) return v; int ec, c, l; if (!CaseEcran(q, ec, c, l)) return v; auto& m = g_mon[ec]; int nc, nl; Grille(ec, nc, nl); RECT o = Case(g_el[g_tenue]); POINT p = q; ScreenToClient(g_bureau, &p);
    float gx = ((p.x - g_a.x + o.left + g_tout.left - m.r.left) / m.ech - MARGE) / CL, gy = ((p.y - g_a.y + o.top + g_tout.top - m.r.top) / m.ech - MARGE) / CH; int x0 = 999, y0 = 999, x1 = -999, y1 = -999;
    for (int i = 0; i < (int)g_el.size(); i++) { auto& e = g_el[i]; if (!e.sel) continue; RECT r = Case(e); float k = g_mon[std::min((size_t)e.ecran, g_mon.size() - 1)].ech; int dx = (int)lroundf((r.left - o.left) / k / CL), dy = (int)lroundf((r.top - o.top) / k / CH), t = Tl(e); v.push_back({ i, ec, dx, dy, t }); x0 = std::min(x0, dx); y0 = std::min(y0, dy); x1 = std::max(x1, dx + t); y1 = std::max(y1, dy + t); }
    if (x1 - x0 > nc || y1 - y0 > nl) return {};      // trop grand pour cet écran
    auto borne = [](int a, int b, int c) { return std::clamp(a, b, std::max(b, c)); }; int bx = borne((int)lroundf(gx), -x0, nc - x1), by = borne((int)lroundf(gy), -y0, nl - y1), mx = bx, my = by; float bd = 1e9f;
    auto libre = [&](int x, int y) { for (auto& a : v) for (auto& e : g_el) if (!e.sel && e.ecran == ec && e.col >= 0 && x + a.c < e.col + Tl(e) && e.col < x + a.c + a.t && y + a.l < e.lig + Tl(e) && e.lig < y + a.l + a.t) return false; return true; };
    for (int x = bx - 1; x <= bx + 1; x++) for (int y = by - 1; y <= by + 1; y++) if (x >= -x0 && x <= nc - x1 && y >= -y0 && y <= nl - y1) { float d = hypotf(x - gx, y - gy); if (d < bd && d < 1.05f && libre(x, y)) { bd = d; mx = x; my = y; } }      // place libre juste à côté, sinon les icônes gênantes se poussent
    for (auto& a : v) { a.c += mx; a.l += my; } return v;
}
static void Montrer_(vector<Pose> v) { auto un = [](const Pose& a) { Elem e; e.ecran = a.ec; e.col = a.c; e.lig = a.l; e.grande = a.t == 2; RECT r = Case(e); InvalidateRect(g_bureau, &r, FALSE); }; if (v.size() == g_poses.size() && std::equal(v.begin(), v.end(), g_poses.begin(), [](auto& a, auto& b) { return a.ec == b.ec && a.c == b.c && a.l == b.l; })) return; for (auto& a : g_poses) un(a); g_poses.swap(v); for (auto& a : g_poses) un(a); }
static bool Reposer(POINT q) {
    auto v = Disposer(q); if (v.empty()) return false; if (v.size() == 1) { auto& a = v[0]; Caser(g_el[a.i], a.ec, a.c, a.l); Garder(); InvalidateRect(g_bureau, nullptr, FALSE); return true; }
    for (auto& a : v) g_el[a.i].col = -5; vector<std::pair<Elem*, POINT>> pousse; for (auto& e : g_el) if (e.col >= 0) for (auto& a : v) if (e.ecran == a.ec && a.c < e.col + Tl(e) && e.col < a.c + a.t && a.l < e.lig + Tl(e) && e.lig < a.l + a.t) { pousse.push_back({ &e, { e.col, e.lig } }); break; }
    for (auto& x : pousse) x.first->col = -5; for (auto& a : v) { auto& e = g_el[a.i]; e.ecran = a.ec; e.col = a.c; e.lig = a.l; } for (auto& x : pousse) Caser(*x.first, v[0].ec, x.second.x, x.second.y); Garder(); InvalidateRect(g_bureau, nullptr, FALSE); return true;
}
static void Deplacer(POINT q) {
    int ec, c, l; if (!CaseEcran(q, ec, c, l)) return; vector<Elem*> s; for (auto& e : g_el) if (e.sel) { e.col = -5; s.push_back(&e); } for (auto e : s) Caser(*e, ec, c, l); Garder(); InvalidateRect(g_bureau, nullptr, FALSE);
}
void BureauVers(const wstring& c, const wstring& k) { wstring r = PochetteRacine(k); for (auto& e : g_el) if (e.chemin == k || e.chemin == r || std::find(e.dedans.begin(), e.dedans.end(), k) != e.dedans.end()) { g_vers[c] = { e.ecran, { e.col, e.lig } }; return; } }
void BureauFormat(const wstring& k, bool gr) {
    if (auto p = PochetteDe(k)) p->grande = gr; PochettesEcrire();
    for (auto& e : g_el) if (e.chemin == k) { e.grande = gr; int nc, nl; Grille(e.ecran, nc, nl); e.col = std::clamp(e.col, 0, std::max(0, nc - Tl(e))); e.lig = std::clamp(e.lig, 0, std::max(0, nl - Tl(e))); vector<std::pair<Elem*, POINT>> v; for (auto& o : g_el) if (&o != &e && o.ecran == e.ecran && o.col < e.col + Tl(e) && e.col < o.col + Tl(o) && o.lig < e.lig + Tl(e) && e.lig < o.lig + Tl(o)) { v.push_back({ &o, { o.col, o.lig } }); o.col = -5; } for (auto& x : v) Caser(*x.first, e.ecran, x.second.x, x.second.y); Garder(); }
    PochettesChange();
}
// L'icône visée se change en dossier pendant qu'on reste dessus
static void Avancer() { double m = Maintenant(); float d = (float)std::min(.05, m - g_cibDer); g_cibDer = m; if (g_cib < 0) return; g_cibT += ((m - g_cibDep > .12 ? 1.f : 0.f) - g_cibT) * (1 - expf(-16 * d)); Redes(g_cib); }
static bool Arme() { return g_cib >= 0 && Maintenant() - g_cibDep > .2; }
static void Viser(int i) { if (i == g_cib) { Avancer(); return; } Redes(g_cib); g_cib = i; g_cibT = 0; g_cibDep = g_cibDer = Maintenant(); if (i >= 0) SetTimer(g_bureau, 3, 15, nullptr); else KillTimer(g_bureau, 3); }
static bool Corbeille(const Elem& e) { return e.chemin[0] == L':'; }
static bool Recoit(const Elem& e) { DWORD a; return !e.poch && (Corbeille(e) || ((a = GetFileAttributesW(e.chemin.c_str())) != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY))); }      // corbeille ou vrai dossier : on lâche dessus
static int Cible(POINT q) {
    ScreenToClient(g_bureau, &q); int i = Sous(q); if (i < 0) return -1; auto& e = g_el[i]; if (e.chemin == g_sortie.cle || (g_tire && g_sortie.cle.empty() && e.sel)) return -1; if (Recoit(e)) { if (!g_tire || Corbeille(e) || !g_sortie.cle.empty()) return i; for (auto& o : g_el) if (o.sel && !Corbeille(o)) return i; return -1; } RECT c = Case(e); float k = g_mon[std::min((size_t)e.ecran, g_mon.size() - 1)].ech, x = (q.x - c.left) / k, y = (q.y - c.top) / k; Rf t = Tuile(e); if (x < t.left - 2 || x > t.right + 2 || y < t.top - 2 || y > t.bottom + 4) return -1; if (e.poch) return i;
    if (!g_tire || EstPochette(g_sortie.membre)) return -1; if (g_sortie.cle.empty()) for (auto& o : g_el) if (o.sel && (o.poch || o.chemin[0] == L':')) return -1; return i;
}
// Un dossier d'icônes jeté : ses icônes avec lui, ou seulement le dossier
static void Jeter(const vector<wstring>& v) { wstring s; for (auto& c : v) if (c[0] != L':') s += c + L"\n"; if (s.empty()) return; wstring f = Donnees() + Format(L"\\liste-%llu.txt", GetTickCount64()); EcrireFichier(f, Utf8(s)); Outil(L"--jeter \"" + f + L"\""); }
void BureauJeter(const vector<wstring>& v) { Jeter(v); }
static void DemanderJeter(const vector<wstring>& po, POINT p) {
    vector<wstring> v; for (auto& k : po) if (auto d = PochetteDe(k)) for (auto& c : PochetteFichiers(*d)) v.push_back(c); int n = (int)v.size(); MenuPetit(p.x, p.y, { { "corbeille", n > 1 ? Format(L"Jeter les %d icônes", n) : L"Jeter l'icône", [v] { Jeter(v); }, true }, { "grille", L"Garder les icônes", [po] { for (auto& k : po) PochetteSeparer(k); PochettesChange(); } } });
}
void BureauDemanderJeter(const wstring& k, POINT p) { DemanderJeter({ k }, p); }
// Un dossier d'icônes lâché sur un vrai dossier : il en devient un vrai, avec ses icônes et ses sous-dossiers
static void VersDossier(const wstring& k, const wstring& dest) {
    auto p = PochetteDe(k); if (!p) return; wstring n = p->nom; for (auto& c : n) if (c < 32 || wcschr(L"\\/:*?\"<>|", c)) c = L'-'; while (!n.empty() && (n.back() == L'.' || n.back() == L' ')) n.pop_back(); if (n.empty()) n = L"Dossier";
    wstring d = dest + L"\\" + n, l; bool ok = CreateDirectoryW(d.c_str(), nullptr) != 0; for (int i = 2; !ok && GetLastError() == ERROR_ALREADY_EXISTS && i < 99; i++) { d = dest + L"\\" + n + Format(L" %d", i); ok = CreateDirectoryW(d.c_str(), nullptr) != 0; } if (!ok) { Pastille("croix", L"Déplacement impossible", -1); return; }
    for (auto& c : PochetteMembres(*p)) if (EstPochette(c)) VersDossier(c, d); else l += c + L"\n"; if (l.empty()) return;
    static int no = 0; wstring f = Donnees() + Format(L"\\liste-%llu-%d.txt", GetTickCount64(), ++no); EcrireFichier(f, Utf8(l)); Outil(L"--deposer deplacer \"" + f + L"\" \"" + d + L"\"");
}
HRESULT DonneesDe(const vector<PIDLIST_ABSOLUTE>& v, IDataObject** d) {      // SHCreateDataObject ne donne pas CF_HDROP sans dossier parent
    ComPtr<IShellItemArray> a; HRESULT h = SHCreateShellItemArrayFromIDLists((UINT)v.size(), (PCIDLIST_ABSOLUTE_ARRAY)v.data(), &a); return FAILED(h) ? h : a->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(d));
}
struct Depot : IDropTarget {
    ULONG __stdcall AddRef() override { return 2; } ULONG __stdcall Release() override { return 1; } HRESULT __stdcall QueryInterface(REFIID i, void** p) override { if (i == IID_IUnknown || i == IID_IDropTarget) { *p = this; return S_OK; } *p = nullptr; return E_NOINTERFACE; }
    DWORD Effet(DWORD k, DWORD ok) { DWORD e = g_tire ? DROPEFFECT_MOVE : (k & MK_CONTROL) ? DROPEFFECT_COPY : (k & MK_SHIFT) ? DROPEFFECT_MOVE : (ok & DROPEFFECT_MOVE) ? DROPEFFECT_MOVE : (ok & DROPEFFECT_COPY) ? DROPEFFECT_COPY : ok & DROPEFFECT_LINK; return e; }
    HRESULT __stdcall DragEnter(IDataObject*, DWORD k, POINTL p, DWORD* e) override { *e = Effet(k, *e); Survoler({ p.x, p.y }); return S_OK; } HRESULT __stdcall DragOver(DWORD k, POINTL p, DWORD* e) override { *e = Effet(k, *e); Survoler({ p.x, p.y }); return S_OK; } HRESULT __stdcall DragLeave() override { Viser(-1); Montrer_({}); FantomeSerrer(false); return S_OK; }
    void Survoler(POINT p) { int i = Cible(p); Viser(i); bool serre = i >= 0 && (g_el[i].poch || Recoit(g_el[i]) || Arme()); FantomeSerrer(serre); Montrer_(g_tire && g_sortie.cle.empty() && !serre ? Disposer(p) : vector<Pose>{}); }
    HRESULT __stdcall Drop(IDataObject* d, DWORD k, POINTL pt, DWORD* e) override {
        POINT p{ pt.x, pt.y }, q = p; ScreenToClient(g_bureau, &q); int i = Sous(q); int ci = Cible(p); bool surDossier = ci >= 0 && Recoit(g_el[ci]), arme = ci >= 0 && !surDossier && (g_el[ci].poch || (ci == g_cib && Arme())); if (surDossier) i = ci; *e = Effet(k, *e); wstring cle = ci >= 0 ? g_el[ci].chemin : L""; Viser(-1); Montrer_({});
        if (g_tire && surDossier) { bool seul = EstPochette(g_sortie.membre); vector<wstring> po; if (seul) po = { g_sortie.membre }; else if (g_sortie.cle.empty()) for (auto& x : g_el) if (x.sel && x.poch) po.push_back(x.chemin); if (!po.empty()) { if (Corbeille(g_el[i])) Plus_tard(30, [po, p] { DemanderJeter(po, p); }); else { wstring dest = g_el[i].chemin; for (auto& x : po) VersDossier(x, dest); } if (seul || !Choix()) { *e = DROPEFFECT_NONE; return S_OK; } } }
        if (g_tire && !surDossier) {
            *e = DROPEFFECT_NONE; if (arme) { vector<wstring> v; if (!g_sortie.cle.empty()) v = { g_sortie.membre }; else for (auto& x : g_el) if (x.sel && x.chemin[0] != L':') v.push_back(x.chemin); PochetteReunir(L'b', cle, v); for (auto& x : g_el) x.sel = false; PochettesChange(); return S_OK; }
            if (g_sortie.cle.empty()) { if (!Reposer(p)) Deplacer(p); return S_OK; } if (i >= 0 && g_el[i].chemin == g_sortie.cle) return S_OK; int ec, c, l; if (CaseEcran(p, ec, c, l)) { PochetteSortir(g_sortie.cle, g_sortie.membre); g_vers[g_sortie.membre] = { ec, { c, l } }; PochettesChange(); } return S_OK;
        }
        FORMATETC f{ CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; STGMEDIUM s{}; if (FAILED(d->GetData(&f, &s))) { *e = DROPEFFECT_NONE; return S_OK; } wstring l; wchar_t b[MAX_PATH * 4]; HDROP h = (HDROP)s.hGlobal; UINT n = DragQueryFileW(h, ~0u, nullptr, 0); for (UINT j = 0; j < n; j++) if (DragQueryFileW(h, j, b, MAX_PATH * 4)) { wstring f1 = b; bool chez = false; if (arme && !surDossier) { for (auto& d1 : Dossiers()) if (!_wcsicmp(DossierDe(f1).c_str(), d1.c_str())) chez = true; if (chez) PochetteReunir(L'b', cle, { f1 }); else g_attend.push_back({ NomDe(f1), cle, GetTickCount64() + 600000 }); } if (!chez) l += f1 + L"\n"; } ReleaseStgMedium(&s); if (arme) PochettesChange(); if (l.empty()) { *e = DROPEFFECT_NONE; return S_OK; }
        wstring t = Donnees() + Format(L"\\liste-%llu.txt", GetTickCount64()); EcrireFichier(t, Utf8(l)); wstring dest = surDossier ? g_el[i].chemin : Dossiers()[0]; if (surDossier && g_el[i].chemin[0] == L':') Outil(L"--jeter \"" + t + L"\""); else Outil(wstring(L"--deposer ") + (*e == DROPEFFECT_COPY ? L"copier" : L"deplacer") + L" \"" + t + L"\" \"" + dest + L"\""); *e = DROPEFFECT_NONE; return S_OK;
    }
};
static Depot g_depot;
struct Vide : IDataObject {                       // on ne tient que des dossiers Nacre : rien à donner aux autres apps
    ULONG n = 1; ULONG __stdcall AddRef() override { return ++n; } ULONG __stdcall Release() override { ULONG r = --n; if (!r) delete this; return r; } HRESULT __stdcall QueryInterface(REFIID i, void** p) override { if (i == IID_IUnknown || i == IID_IDataObject) { *p = this; AddRef(); return S_OK; } *p = nullptr; return E_NOINTERFACE; }
    HRESULT __stdcall GetData(FORMATETC*, STGMEDIUM*) override { return DV_E_FORMATETC; } HRESULT __stdcall GetDataHere(FORMATETC*, STGMEDIUM*) override { return DV_E_FORMATETC; } HRESULT __stdcall QueryGetData(FORMATETC*) override { return DV_E_FORMATETC; } HRESULT __stdcall GetCanonicalFormatEtc(FORMATETC*, FORMATETC* o) override { o->ptd = nullptr; return E_NOTIMPL; } HRESULT __stdcall SetData(FORMATETC*, STGMEDIUM*, BOOL) override { return E_NOTIMPL; }
    HRESULT __stdcall EnumFormatEtc(DWORD, IEnumFORMATETC** e) override { *e = nullptr; return E_NOTIMPL; } HRESULT __stdcall DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*) override { return OLE_E_ADVISENOTSUPPORTED; } HRESULT __stdcall DUnadvise(DWORD) override { return OLE_E_ADVISENOTSUPPORTED; } HRESULT __stdcall EnumDAdvise(IEnumSTATDATA**) override { return OLE_E_ADVISENOTSUPPORTED; }
};
struct Source : IDropSource {
    ULONG __stdcall AddRef() override { return 2; } ULONG __stdcall Release() override { return 1; } HRESULT __stdcall QueryInterface(REFIID i, void** p) override { if (i == IID_IUnknown || i == IID_IDropSource) { *p = this; return S_OK; } *p = nullptr; return E_NOINTERFACE; }
    HRESULT __stdcall QueryContinueDrag(BOOL ech, DWORD k) override { FantomeSuivre(); if (ech) return DRAGDROP_S_CANCEL; return (k & (MK_LBUTTON | MK_RBUTTON)) ? S_OK : DRAGDROP_S_DROP; }
    HRESULT __stdcall GiveFeedback(DWORD) override { FantomeSuivre(); SetCursor(LoadCursorW(nullptr, IDC_ARROW)); return S_OK; }
};
static void Promener(const vector<wstring>& fichiers, const vector<wstring>& sources, const vector<POINT>& places = {}) {
    static Source so; vector<PIDLIST_ABSOLUTE> v; for (auto& f : fichiers) if (auto p = ILCreateFromPathW(f.c_str())) v.push_back(p); ComPtr<IDataObject> d;
    if (v.empty()) d.Attach(new Vide); else DonneesDe(v, &d); for (auto p : v) ILFree(p); if (!d) return;
    DWORD e = 0; g_tire = d.Get(); FantomeMontrer(sources, (int)sources.size(), places); BarreAccueil(true); DoDragDrop(d.Get(), &so, DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &e); BarreAccueil(false); FantomeCacher(); g_tire = nullptr; Viser(-1); Montrer_({});
}
static void Tirer() { vector<wstring> f, s; vector<POINT> pl; if (g_tenue < 0 || g_tenue >= (int)g_el.size()) return; std::vector<const Elem*> o{ &g_el[g_tenue] }; for (auto& e : g_el) if (e.sel && &e != o[0]) o.push_back(&e); for (auto q : o) { auto& e = *q; if (!e.sel) continue; Rf t = Tuile(e); if (!e.poch) t = Boite(CL / 2 - 23, 11, 46, 46); RECT c = Case(e); float k = g_mon[std::min((size_t)e.ecran, g_mon.size() - 1)].ech; pl.push_back({ c.left + (int)((t.left + t.right) / 2 * k) - g_a.x, c.top + (int)((t.top + t.bottom) / 2 * k) - g_a.y }); if (!e.poch && e.chemin[0] != L':') f.push_back(e.chemin); s.push_back(e.poch ? e.chemin : e.source); } if (!s.empty()) Promener(f, s, pl); g_tenue = -1; }
void BureauTirerMembre(const wstring& k, const wstring& m) { for (auto& e : g_el) e.sel = false; g_sortie = { k, m }; Promener(EstPochette(m) ? vector<wstring>{} : vector<wstring>{ m }, { m }); g_sortie = {}; }

// ── Renommer ──
struct Renommer : Surface {
    wstring chemin, t, ext, mere; bool tout = true; void Perdu() override { if (visible) Valider(); }
    void Valider() { if (!visible) return; Cacher(); wstring n = t; for (auto& c : n) if (wcschr(L"\\/:*?\"<>|", c)) c = L'-'; if (n.empty()) return; if (auto p = PochetteDe(chemin)) { if (p->nom != n) { p->nom = n; PochettesEcrire(); PochettesChange(); } return; } wstring d = DossierDe(chemin) + L"\\" + n + ext; if (d == chemin) return; if (!MoveFileW(chemin.c_str(), d.c_str())) { Pastille("croix", L"Renommage impossible", -1); return; } PochetteRenommerCle(chemin, d); for (auto& e : g_el) if (e.chemin == chemin) e.chemin = d; Garder(); PochettesChange(); }
    void Touche(UINT k) override { if (k == VK_RETURN) Valider(); else if (k == VK_ESCAPE) Cacher(); }
    void Car(wchar_t c) override { if (c == 8) { if (tout) t.clear(); else if (!t.empty()) t.pop_back(); } else if (c >= 32) { if (tout) t.clear(); t += c; } else return; tout = false; Redessiner(); }
    void Peindre(Toile& g) override { Rf p{ 20, 20, L() - 20, Ha() - 20 }; g.Ombre(p, 14, 12, .35f); g.Plein(p, 14, T.fond); g.NacreContour(p, 14, .9f); float w = std::min(g.Largeur(t, 13.5f, 500), p.right - p.left - 32); if (tout) g.Plein(Boite(p.left + 14, p.top + 9, w + 4, 22), 5, Fondu(T.acc[1], .35f)); g.Texte(t, { p.left + 16, p.top, p.right - 14, p.bottom }, 13.5f, 500, T.texte); g.Nacre(Boite(p.left + 17 + w, p.top + 11, 2, 18), 1); }
    void Go(const Elem& e) { chemin = e.chemin; bool dos = e.poch || (GetFileAttributesW(chemin.c_str()) & FILE_ATTRIBUTE_DIRECTORY) != 0; wstring n = e.poch ? e.nom : NomDe(chemin); size_t p = dos ? wstring::npos : n.rfind(L'.'); ext = p == wstring::npos ? L"" : n.substr(p); t = n.substr(0, p); tout = true; RECT c = Case(e); OffsetRect(&c, g_tout.left, g_tout.top); ech = g_mon[e.ecran].ech; int w = (int)(280 * ech), h2 = (int)(80 * ech); Placer(std::clamp((int)(c.left + c.right - w) / 2, (int)g_mon[e.ecran].r.left, (int)g_mon[e.ecran].r.right - w), c.bottom - h2 + (int)(14 * ech), w, h2); Montrer(true); }
};
static Renommer* Re() { static Renommer* r = nullptr; if (!r) { r = new Renommer; r->Creer(WS_EX_TOOLWINDOW); } return r; }
static void Renomme() { for (auto& e : g_el) if (e.sel && e.chemin[0] != L':') { Re()->Go(e); return; } }
void BureauRenommerMembre(const wstring& k, const wstring& m) { wstring r = PochetteRacine(k); for (auto& e : g_el) if (e.chemin == r) { Elem x = e; x.chemin = m; x.poch = false; Re()->Go(x); return; } }

// ── Rangement du bureau par genre ──
static void Regrouper() { vector<wstring> v; for (auto& e : g_el) if (e.sel && e.chemin[0] != L':' && (e.poch || !(GetFileAttributesW(e.chemin.c_str()) & FILE_ATTRIBUTE_DIRECTORY))) v.push_back(e.chemin); if (v.size() < 2) return; auto i = std::find_if(v.begin(), v.end(), EstPochette); wstring c = i == v.end() ? v[0] : *i; PochetteReunir(L'b', c, v, true); for (auto& e : g_el) e.sel = false; PochettesChange(); }
static wstring Avant(const wchar_t* f) { return Donnees() + L"\\" + f + L".avant"; }
static void DemanderGenres() { wstring s; for (auto& e : g_el) if (!e.poch && e.chemin[0] != L':') s += e.chemin + L"\n"; wstring f = Donnees() + L"\\genres-liste.txt"; EcrireFichier(f, Utf8(s)); Outil(L"--genres \"" + f + L"\"" + Format(L" %llu", (unsigned long long)(ULONG_PTR)g_bureau)); }
static void RangerGenres() {
    wstring f = Donnees() + L"\\genres.txt"; std::map<wstring, vector<wstring>> g; for (auto& l : Couper(Utf16(LireFichier(f)), L'\n')) { auto c = Couper(l, L'\t'); if (c.size() == 2 && Existe(c[1])) g[c[0]].push_back(c[1]); } DeleteFileW(f.c_str()); vector<wstring> seuls;
    auto deja = [](const wstring& n) { for (auto& p : g_poch) if (p.lieu == L'b' && SansAccent(p.nom) == SansAccent(n)) return p.Cle(); return wstring(); };
    for (auto i = g.begin(); i != g.end();) { bool app = i->first != L"Images" && i->first != L"Vidéos" && i->first != L"Archives" && i->first != L"Documents" && i->first != L"Code" && i->first != L"Applications"; wstring fin = Bas(i->second[0]); fin = fin.size() > 4 ? fin.substr(fin.size() - 4) : L""; if (app && i->second.size() == 1 && deja(i->first).empty() && (fin == L".lnk" || fin == L".url" || fin == L".exe")) { seuls.push_back(i->second[0]); i = g.erase(i); } else ++i; } if (!seuls.empty()) { auto& v = g[L"Applications"]; v.insert(v.end(), seuls.begin(), seuls.end()); }
    PochettesEcrire(); CopyFileW((Donnees() + L"\\pochettes.txt").c_str(), Avant(L"pochettes.txt").c_str(), FALSE); CopyFileW((Donnees() + L"\\bureau.txt").c_str(), Avant(L"bureau.txt").c_str(), FALSE); int n = 0;
    for (auto& [nom, v] : g) { wstring k = deja(nom); if (!k.empty()) { PochetteReunir(L'b', k, v); n++; } else if (v.size() > 1) { k = PochetteReunir(L'b', v[0], v); if (auto p = PochetteDe(k)) p->nom = nom; n++; } }
    if (!n) { DeleteFileW(Avant(L"pochettes.txt").c_str()); Pastille("verif", L"Rien à ranger", -1); return; } g_vers.clear(); PochettesEcrire(); PochettesChange(); for (auto& e : g_el) e.col = -1; for (auto& e : g_el) Placer(e); Garder(); InvalidateRect(g_bureau, nullptr, FALSE); Journal(L"bureau rangé : %d dossiers", n);
}
static void AnnulerGenres() { MoveFileExW(Avant(L"pochettes.txt").c_str(), (Donnees() + L"\\pochettes.txt").c_str(), MOVEFILE_REPLACE_EXISTING); MoveFileExW(Avant(L"bureau.txt").c_str(), (Donnees() + L"\\bureau.txt").c_str(), MOVEFILE_REPLACE_EXISTING); PochettesLire(); PochettesChange(); }

static void MenuIcone(int i, POINT p) {
    vector<wstring> v; for (auto& e : g_el) if (e.sel && !e.poch) v.push_back(e.chemin); wstring c = g_el[i].chemin; if (R.options || c[0] == L':') { MenuComplet(v, p); return; } bool un = v.size() == 1; vector<Entree> e{ { "sortie", L"Ouvrir", [v] { for (auto& x : v) Ouvrir(x); } } };
    if (un) { e.push_back({ "cadenas", L"Ouvrir en administrateur", [c] { Outil(L"--admin \"" + c + L"\""); } }); e.push_back({ "dossier", L"Emplacement du fichier", [c] { Outil(L"--emplacement \"" + c + L"\""); } }); } e.push_back({ nullptr, L"", {} }); e.push_back({ "copier", L"Copier", [] { Outil(L"--copier " + Liste()); } });
    if (un) e.push_back({ "crayon", L"Renommer", [] { Renomme(); } }); else e.push_back({ "grille", L"Regrouper", [] { Regrouper(); } }); e.push_back({ "reglages", L"Toutes les options", [v, p] { MenuComplet(v, p); } }); if (un) e.push_back({ "info", L"Propriétés", [c] { Outil(L"--proprietes \"" + c + L"\""); } }); e.push_back({ nullptr, L"", {} }); e.push_back({ "corbeille", L"Supprimer", [] { Outil(L"--jeter " + Liste()); }, true }); MenuPetit(p.x, p.y, e);
}
static void MenuFond(POINT p) {
    vector<Entree> v{ { "dossier", L"Nouveau dossier", [p] { wstring d = Dossiers()[0], n = d + L"\\Nouveau dossier"; for (int i = 2; !CreateDirectoryW(n.c_str(), nullptr) && i < 99; i++) n = d + Format(L"\\Nouveau dossier %d", i); BureauRelire(); for (auto& e : g_el) e.sel = e.chemin == n; Deplacer(p); Renomme(); } }, { "coller", L"Coller", [] { Outil(L"--coller"); } }, { "actualiser", L"Actualiser", [] { IconesOublier(); BureauRelire(); InvalidateRect(g_bureau, nullptr, FALSE); } }, { nullptr, L"", {} },
        { "grille", L"Ranger par genre", [] { DemanderGenres(); } } }; if (Existe(Avant(L"pochettes.txt"))) v.push_back({ "retour", L"Annuler le rangement", [] { AnnulerGenres(); } });
    for (auto& e : vector<Entree>{ { "trier", L"Aligner les icônes", [] { for (auto& e : g_el) e.col = -1; for (auto& e : g_el) Placer(e); Garder(); InvalidateRect(g_bureau, nullptr, FALSE); } }, { "bureau", R.icones ? L"Cacher les icônes" : L"Afficher les icônes", [] { R.icones = !R.icones; R.Ecrire(); InvalidateRect(g_bureau, nullptr, FALSE); } }, { nullptr, L"", {} },
        { "image", L"Fond d'écran", [] { Outil(L"--reglages fond"); } }, { "ecran", L"Affichage", [] { Ouvrir(L"ms-settings:display"); } }, { "reglages", L"Réglages de Nacre", [] { Outil(L"--reglages"); } }, { "idee", L"Suggérer une idée", [] { Outil(L"--reglages suggestions"); } } }) v.push_back(e);
    MenuPetit(p.x, p.y, v);
}
static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) };
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT s; HDC dc = BeginPaint(h, &s); Dessiner(dc, s.rcPaint); EndPaint(h, &s); return 0; }
    case WM_WINDOWPOSCHANGING: ((WINDOWPOS*)l)->hwndInsertAfter = HWND_BOTTOM; return 0;
    case WM_MOUSEACTIVATE: return MA_ACTIVATE;
    case WM_LBUTTONDOWN: { FermerPanneaux(); SetFocus(h); int i = Sous(p); bool ctrl = (w & MK_CONTROL) != 0; if (i < 0) { if (!ctrl) Deselect(); g_rect = true; g_a = g_b = p; } else { if (ctrl) g_el[i].sel = !g_el[i].sel; else if (!g_el[i].sel) { Deselect(); g_el[i].sel = true; } g_presse = true; g_a = p; g_tenue = i; Redes(i); } SetCapture(h); return 0; }
    case WM_MOUSEMOVE: {
        if (g_rect) { RECT av{ std::min(g_a.x, g_b.x) - 2, std::min(g_a.y, g_b.y) - 2, std::max(g_a.x, g_b.x) + 2, std::max(g_a.y, g_b.y) + 2 }; g_b = p; RECT ap{ std::min(g_a.x, g_b.x) - 2, std::min(g_a.y, g_b.y) - 2, std::max(g_a.x, g_b.x) + 2, std::max(g_a.y, g_b.y) + 2 }, u; for (int i = 0; i < (int)g_el.size(); i++) { RECT c = Case(g_el[i]), x; InflateRect(&c, -8, -8); bool s = IntersectRect(&x, &c, &ap) != 0; if (s != g_el[i].sel) { g_el[i].sel = s; Redes(i); } } UnionRect(&u, &av, &ap); InvalidateRect(h, &u, FALSE); return 0; }
        if (g_presse && (abs(p.x - g_a.x) > 6 || abs(p.y - g_a.y) > 6)) { g_presse = false; ReleaseCapture(); Tirer(); return 0; }
        int i = Sous(p), di = i >= 0 ? Dedans(g_el[i], p) : -1; if (i != g_vise || di != g_viseI) { Redes(g_vise); g_vise = i; g_viseI = di; Redes(i); TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h }; TrackMouseEvent(&t); } return 0; }
    case WM_MOUSELEAVE: Redes(g_vise); g_vise = -1; return 0;
    case WM_LBUTTONUP: if (GetCapture() == h) ReleaseCapture(); if (g_rect) { g_rect = false; InvalidateRect(h, nullptr, FALSE); } if (g_presse) { g_presse = false; int i = Sous(p); if (i >= 0 && g_el[i].poch && !(w & MK_CONTROL)) { int di = Dedans(g_el[i], p); g_el[i].sel = false; Redes(i); if (di >= 0 && (di < 8 || g_el[i].dedans.size() == 9)) { wstring c = g_el[i].dedans[di]; if (EstPochette(c)) PochetteOuvrir(c, TuileEcran(g_el[i], di), false); else Ouvrir(c); } else PochetteOuvrir(g_el[i].chemin, TuileEcran(g_el[i]), false); } } return 0;
    case WM_LBUTTONDBLCLK: { int i = Sous(p); if (i >= 0 && !g_el[i].poch) Ouvrir(g_el[i].chemin); return 0; }
    case WM_RBUTTONUP: { FermerPanneaux(); int i = Sous(p); POINT e = p; ClientToScreen(h, &e); if (i < 0) { Deselect(); MenuFond(e); } else { if (!g_el[i].sel) { Deselect(); g_el[i].sel = true; Redes(i); } if (g_el[i].poch) { wstring k = g_el[i].chemin; PochetteMenu(k, e.x, e.y, TuileEcran(g_el[i]), false); } else MenuIcone(i, e); } return 0; }
    case WM_KEYDOWN:
        if (w == VK_RETURN) { for (auto& e : g_el) if (e.sel) { if (e.poch) { PochetteOuvrir(e.chemin, TuileEcran(e), false); break; } Ouvrir(e.chemin); } } else if (w == VK_F2) Renomme(); else if (w == VK_F5) { BureauRelire(); } else if (w == 'G' && GetKeyState(VK_CONTROL) < 0) Regrouper(); else if (w == VK_DELETE) { if (Choix()) Outil(L"--jeter " + Liste()); vector<wstring> po; for (auto& e : g_el) if (e.sel && e.poch) { po.push_back(e.chemin); g_vise = -1; } if (!po.empty()) { POINT q; for (auto& e : g_el) if (e.chemin == po[0]) { RECT r = TuileEcran(e); q = { r.right, r.bottom }; } DemanderJeter(po, q); } } else if (w == 'A' && GetKeyState(VK_CONTROL) < 0) { for (auto& e : g_el) e.sel = true; InvalidateRect(h, nullptr, FALSE); } else if (w == 'V' && GetKeyState(VK_CONTROL) < 0) Outil(L"--coller"); else if (w == 'C' && GetKeyState(VK_CONTROL) < 0 && Choix()) Outil(L"--copier " + Liste()); return 0;
    case WM_SYSCOMMAND: if ((w & 0xFFF0) == SC_CLOSE) { MenuAlim(); return 0; } break;
    case WM_CLOSE: return 0;
    case WM_TIMER: if (w == 3) Avancer(); return 0;
    case WM_APP + 5: Renomme(); return 0; case WM_APP + 6: Regrouper(); return 0; case WM_APP + 7: RangerGenres(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
void BureauRedessiner() { if (g_bureau) InvalidateRect(g_bureau, nullptr, FALSE); }
void BureauRefaire() {
    if (!g_bureau) return; g_mon = Moniteurs(); g_tout = g_mon[0].r; for (auto& m : g_mon) UnionRect(&g_tout, &g_tout, &m.r);
    SetWindowPos(g_bureau, HWND_BOTTOM, g_tout.left, g_tout.top, g_tout.right - g_tout.left, g_tout.bottom - g_tout.top, SWP_NOACTIVATE | SWP_SHOWWINDOW); Fonds(); BureauRelire();
}
void BureauDebut() {
    WNDCLASSW c{}; c.style = CS_DBLCLKS; c.lpfnWndProc = Proc; c.hInstance = GetModuleHandleW(nullptr); c.hCursor = LoadCursorW(nullptr, IDC_ARROW); c.lpszClassName = L"Nacre.Bureau";   // pas « Progman » : l'explorateur en coulisse renoncerait à être le bureau
    RegisterClassW(&c);
    g_bureau = CreateWindowExW(WS_EX_TOOLWINDOW | (g_essai ? WS_EX_NOACTIVATE : 0), c.lpszClassName, g_essai ? L"essai" : L"Nacre", WS_POPUP | WS_CLIPCHILDREN, 0, 0, 1, 1, nullptr, nullptr, c.hInstance, nullptr);
    if (!g_essai) CoquilleDebut();
    RegisterDragDrop(g_bureau, &g_depot); BureauRefaire();
    for (auto& d : Dossiers()) std::thread([d] { HANDLE h = FindFirstChangeNotificationW(d.c_str(), FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_ATTRIBUTES); if (h == INVALID_HANDLE_VALUE) return; while (WaitForSingleObject(h, INFINITE) == WAIT_OBJECT_0) { Sleep(150); FindNextChangeNotification(h); DansInterface([] { PochettesChange(); }); } }).detach();
}
void BureauMontrer() {
    vector<HWND> v; for (auto& f : g_fen) if (!f.mini) v.push_back(f.h);
    if (!v.empty()) { g_reduites = v; for (auto h : v) ShowWindowAsync(h, SW_SHOWMINNOACTIVE); } else { for (int i = (int)g_reduites.size() - 1; i >= 0; i--) if (IsWindow(g_reduites[i])) ShowWindowAsync(g_reduites[i], SW_SHOWNOACTIVATE); g_reduites.clear(); }
}
bool PhotoBureau(const wstring& c, int cib) {      // l'écran d'essai, dessiné à part
    if (!g_bureau) return false; int w = g_mon[0].r.right - g_mon[0].r.left, h = g_mon[0].r.bottom - g_mon[0].r.top; if (cib >= 0 && cib < (int)g_el.size()) { g_cib = cib; g_cibT = 1; } HDC d = CreateCompatibleDC(nullptr); BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32 }; void* px; HBITMAP b = CreateDIBSection(d, &bi, DIB_RGB_COLORS, &px, nullptr, 0); HGDIOBJ o = SelectObject(d, b);
    RECT z{ g_mon[0].r.left - g_tout.left, g_mon[0].r.top - g_tout.top, 0, 0 }; z.right = z.left + w; z.bottom = z.top + h; SetViewportOrgEx(d, -z.left, -z.top, nullptr); Dessiner(d, z); GdiFlush(); auto p = (uint32_t*)px; for (int i = 0; i < w * h; i++) p[i] |= 0xFF000000; bool ok = EcrirePng(c, px, w, h, w * 4); SelectObject(d, o); DeleteObject(b); DeleteDC(d); g_cib = -1; g_cibT = 0; return ok;
}
void PhotosPoses(const wstring& d) {               // un groupe tenu, sa place prévue, et la corbeille visée
    int n = 0; for (int i = 1; i < (int)g_el.size() && n < 5; i++) if (i % 3) { g_el[i].sel = true; if (g_tenue < 0) g_tenue = i; n++; } if (g_tenue < 0) return; RECT c = Case(g_el[g_tenue]); g_a = { (c.left + c.right) / 2, (c.top + c.bottom) / 2 }; POINT p{ g_a.x + (int)(5.3f * CL), g_a.y + (int)(2.2f * CH) }; ClientToScreen(g_bureau, &p);
    g_poses = Disposer(p); PhotoBureau(d + L"\\poses.png", 0); g_poses.clear(); Reposer(p); PhotoBureau(d + L"\\poses-apres.png", -1);
}
