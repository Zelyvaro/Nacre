#include "dessin.h"
#include <dwrite_3.h>

static ComPtr<ID2D1Factory> g_d2d;
static ComPtr<ID2D1DCRenderTarget> g_rt;
ComPtr<IDWriteFactory> g_dw;
ComPtr<IWICImagingFactory> g_wic;
static wstring g_police; static ComPtr<IDWriteFontCollection> g_famille;
Theme T;
static vector<Surface*> g_surfaces;

double Maintenant() {
    static LARGE_INTEGER f = [] { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }();
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    return (double)t.QuadPart / f.QuadPart;
}

// La police de Nacre vit dans l'exe : lue sur place, sans copie ni installation
struct Tenue : IUnknown { ULONG __stdcall AddRef() override { return 2; } ULONG __stdcall Release() override { return 1; } HRESULT __stdcall QueryInterface(REFIID i, void** p) override { *p = i == __uuidof(IUnknown) ? this : nullptr; return *p ? S_OK : E_NOINTERFACE; } };
// Toutes les graisses d'un seul fichier : Windows n'en voit qu'une si on ne les lui déclare pas, et épaissit lui-même le reste
static bool Graisses(IDWriteFontSetBuilder1* b, IDWriteFontFile* d) {
    ComPtr<IDWriteFactory6> f; if (FAILED(g_dw.As(&f))) return SUCCEEDED(b->AddFontFile(d));
    for (int p = 300; p <= 800; p += 50) { DWRITE_FONT_AXIS_VALUE a{ DWRITE_FONT_AXIS_TAG_WEIGHT, (float)p }; ComPtr<IDWriteFontFaceReference1> r; wstring n = std::to_wstring(p), t = L"Nacre UI " + n; DWRITE_FONT_PROPERTY q[] = { { DWRITE_FONT_PROPERTY_ID_WEIGHT_STRETCH_STYLE_FAMILY_NAME, L"Nacre UI", L"en-us" }, { DWRITE_FONT_PROPERTY_ID_TYPOGRAPHIC_FAMILY_NAME, L"Nacre UI", L"en-us" }, { DWRITE_FONT_PROPERTY_ID_WEIGHT_STRETCH_STYLE_FACE_NAME, n.c_str(), L"en-us" }, { DWRITE_FONT_PROPERTY_ID_FULL_NAME, t.c_str(), L"en-us" }, { DWRITE_FONT_PROPERTY_ID_WEIGHT, n.c_str(), nullptr }, { DWRITE_FONT_PROPERTY_ID_STRETCH, L"5", nullptr }, { DWRITE_FONT_PROPERTY_ID_STYLE, L"0", nullptr } }; if (FAILED(f->CreateFontFaceReference(d, 0, DWRITE_FONT_SIMULATIONS_NONE, &a, 1, &r)) || FAILED(b->AddFontFaceReference(r.Get(), q, 7))) return false; } return true;
}
static void PoliceCharger() {
    static Tenue moi; static ComPtr<IDWriteInMemoryFontFileLoader> l; HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(1), L"POLICE"); HGLOBAL m = r ? LoadResource(nullptr, r) : nullptr; ComPtr<IDWriteFactory5> f; ComPtr<IDWriteFontFile> d; ComPtr<IDWriteFontSetBuilder1> b; ComPtr<IDWriteFontSet> s; ComPtr<IDWriteFontCollection1> c;
    if (m && SUCCEEDED(g_dw.As(&f)) && SUCCEEDED(f->CreateInMemoryFontFileLoader(&l)) && SUCCEEDED(f->RegisterFontFileLoader(l.Get())) && SUCCEEDED(l->CreateInMemoryFontFileReference(f.Get(), LockResource(m), SizeofResource(nullptr, r), &moi, &d)) && SUCCEEDED(f->CreateFontSetBuilder(&b)) && Graisses(b.Get(), d.Get()) && SUCCEEDED(b->CreateFontSet(&s)) && SUCCEEDED(f->CreateFontCollectionFromFontSet(s.Get(), &c))) { UINT32 i; BOOL ok = FALSE; c->FindFamilyName(L"Nacre UI", &i, &ok); if (ok) { g_famille = c; g_police = L"Nacre UI"; } }
}

void DessinDebut() {
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, g_d2d.GetAddressOf());
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)g_dw.GetAddressOf());
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g_wic));
    // Type logiciel : le pilote graphique n'est jamais chargé (c'est lui qui pèse le plus lourd).
    auto p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    g_d2d->CreateDCRenderTarget(&p, &g_rt);
    g_police = L"Segoe UI"; PoliceCharger();
    // L'ajustement à la grille troue les arches des petites tailles (m, n) : il est coupé
    ComPtr<IDWriteFactory3> f3; ComPtr<IDWriteRenderingParams3> rp; if (g_rt && SUCCEEDED(g_dw.As(&f3)) && SUCCEEDED(f3->CreateCustomRenderingParams(1.8f, .6f, .6f, 0, DWRITE_PIXEL_GEOMETRY_FLAT, DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC, DWRITE_GRID_FIT_MODE_DISABLED, &rp))) g_rt->SetTextRenderingParams(rp.Get());
    T.Charger();
}

// ── Thème ──
void Theme::Charger() {
    clair = R.theme == L"perle";
    if (clair) {
        fond = C(0xF7F5F4); carte = C(0xFFFFFF); plein = C(0x14161E, .055f); appui = C(0x14161E, .10f); trait = C(0x14161E, .09f);
        texte = C(0x15171E); doux = C(0x676B79); rouge = C(0xD8434E);
    } else {
        fond = C(0x0C0E13); carte = C(0x151820); plein = C(0xE8ECFF, .075f); appui = C(0xE8ECFF, .13f); trait = C(0xE8ECFF, .085f);
        texte = C(0xF3F4F8); doux = C(0x9299AB); rouge = C(0xFF6B72);
    }
    struct { const wchar_t* n; unsigned c[4]; } t[] = {
        { L"nacre",  { 0xF9B7D2, 0xB7BEFF, 0xA5EEDD, 0xFFE2AE } },
        { L"corail", { 0xFF9D7E, 0xFF7B72, 0xFF6F91, 0xFFB38A } },
        { L"menthe", { 0x8FF0C4, 0x5FE0B7, 0x4FD0C9, 0xC4F5B8 } },
        { L"ciel",   { 0x9AD8FF, 0x6BB7FF, 0x7F9CFF, 0xB6ECFF } },
        { L"citron", { 0xF4F08A, 0xE1EB6A, 0xBCE87B, 0xFFE07A } },
        { L"craie",  { 0xFFFFFF, 0xE6E8F0, 0xD5D9E6, 0xFFFFFF } },
    };
    int k = 0; for (int i = 0; i < 6; i++) if (R.accent == t[i].n) k = i;
    for (int i = 0; i < 4; i++) {
        acc[i] = C(t[k].c[i]);
        if (clair) acc[i] = Entre(acc[i], C(k == 5 ? 0x30333D : t[k].c[(i + 1) % 4]), .25f), acc[i].r *= .97f, acc[i].g *= .94f, acc[i].b *= .98f;
    }
    surAccent = C(0x12131A);
    if (clair && k == 5) surAccent = C(0xFFFFFF);
}

// ── Icônes au trait, grille de 24 ──
struct Trace { const char* nom; const char* d; };
static const Trace TRACES[] = {
    { "chercher", "M11 4a7 7 0 1 0 0 14a7 7 0 0 0 0-14z M20 20l-4-4" },
    { "reglages", "M4 7h10 M18 7h2 M4 17h2 M10 17h10 M16 5a2 2 0 1 0 0 4a2 2 0 0 0 0-4z M8 15a2 2 0 1 0 0 4a2 2 0 0 0 0-4z" },
    { "alim", "M12 3v9 M6.6 7a8 8 0 1 0 10.8 0" },
    { "son", "M11 5L6.5 9H3v6h3.500L11 19z M15 9a4.200 4.200 0 0 1 0 6 M17.800 6.200a8.200 8.200 0 0 1 0 11.600" },
    { "sonbas", "M11 5L6.5 9H3v6h3.500L11 19z M15 9a4.200 4.200 0 0 1 0 6" },
    { "muet", "M11 5L6.5 9H3v6h3.500L11 19z M16 9.500l5 5 M21 9.500l-5 5" },
    { "micro", "M12 3a3 3 0 0 0-3 3v5a3 3 0 0 0 6 0V6a3 3 0 0 0-3-3z M5.500 11a6.500 6.500 0 0 0 13 0 M12 17.500V21" },
    { "filaire", "M4 5h16v10H4z M8 19h8 M12 15v4 M8 9v2 M12 9v2 M16 9v2" },
    { "wifi", "M2.500 9a14 14 0 0 1 19 0 M5.500 12.500a9.500 9.500 0 0 1 13 0 M8.700 16a5 5 0 0 1 6.600 0 M12 19.500v.01" },
    { "horsligne", "M3 3l18 18 M8.700 16a5 5 0 0 1 6.600 0 M5.500 12.500a9.500 9.500 0 0 1 4-2.300 M14.500 10.200a9.500 9.500 0 0 1 4 2.300 M12 19.500v.01" },
    { "haut", "M6 15l6-6 6 6" }, { "bas", "M6 9l6 6 6-6" }, { "droite", "M9 6l6 6-6 6" }, { "gauche", "M15 6l-6 6 6 6" },
    { "croix", "M6 6l12 12 M18 6L6 18" }, { "plus", "M12 5v14 M5 12h14" }, { "verif", "M5 12.500l4.500 4.500L19 7.500" },
    { "dossier", "M3 7a2 2 0 0 1 2-2h4l2 2.500h8a2 2 0 0 1 2 2V17a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z" },
    { "ecran", "M3 5h18v11H3z M8 20h8 M12 16v4" },
    { "image", "M4 4h16v16H4z M4 16l4.500-4.500 3.500 3.500 3-3 5 5 M9 7.500a1.500 1.500 0 1 0 0 3a1.500 1.500 0 0 0 0-3z" },
    { "cloche", "M6 9a6 6 0 0 1 12 0c0 6 2.500 7.500 2.500 7.500h-17S6 15 6 9z M10 20a2.200 2.200 0 0 0 4 0" },
    { "lecture", "M7 4.500v15l12-7.500z" }, { "pause", "M8 5v14 M16 5v14" },
    { "suivant", "M5 5v14l10-7z M19 5v14" }, { "precedent", "M19 5v14L9 12z M5 5v14" },
    { "idee", "M9 18h6 M10 21h4 M12 3a6 6 0 0 0-3.600 10.800c.8.7 1.100 1.400 1.100 2.200h5c0-.8.3-1.500 1.100-2.200A6 6 0 0 0 12 3z" }, { "etoile", "M12 3l2.200 6.800L21 12l-6.800 2.200L12 21l-2.200-6.800L3 12l6.800-2.200z" }, { "outil", "M14.500 6.500a4.500 4.500 0 0 1 5.800-1.300l-3 3 .5 2 2 .5 3-3a4.500 4.500 0 0 1-6.300 5.300L8 21.500a2.100 2.100 0 0 1-3-3l8.500-8.500a4.500 4.500 0 0 1 1-3.500z" }, { "alerte", "M12 4l9 16H3z M12 10v4.500 M12 17.300v.01" }, { "envoi", "M21 3L10 14 M21 3l-7 18-4-7-7-4z" }, { "actualiser", "M19.500 12a7.500 7.500 0 1 1-2.200-5.300L20 9.300 M20 4.500v4.800h-4.800" }, { "bouclier", "M12 3l8 3v6c0 4.500-3.300 7.800-8 9-4.700-1.200-8-4.500-8-9V6z M9 12l2.200 2.200L15.500 10" }, { "tourner", "M4.500 12a7.500 7.500 0 1 0 2.200-5.300L4 9.300 M4 4.500v4.800h4.800" },
    { "lune", "M20 14A8.500 8.500 0 0 1 10 4a8.500 8.500 0 1 0 10 10z" },
    { "soleil", "M12 8a4 4 0 1 0 0 8a4 4 0 0 0 0-8z M12 2.500v2 M12 19.500v2 M2.500 12h2 M19.500 12h2 M5.300 5.300l1.400 1.400 M17.300 17.300l1.400 1.400 M5.300 18.700l1.400-1.400 M17.300 6.700l1.400-1.400" },
    { "cadenas", "M5 11h14v9H5z M8 11V8a4 4 0 0 1 8 0v3" },
    { "sortie", "M10 4H5v16h5 M15 8l4 4-4 4 M19 12H9" },
    { "redemarrer", "M20 11a8 8 0 1 0-1.500 6 M20 5v6h-6" },
    { "epingle", "M9 4h6l-1 6 3 3v2H7v-2l3-3z M12 15v5" },
    { "corbeille", "M4 7h16 M9 7V4h6v3 M6 7l1 13h10l1-13 M10 11v5 M14 11v5" },
    { "calcul", "M6 3h12v18H6z M9 7h6 M9 12v.01 M12 12v.01 M15 12v.01 M9 16v.01 M12 16v.01 M15 16v.01" },
    { "web", "M12 3a9 9 0 1 0 0 18a9 9 0 0 0 0-18z M3 12h18 M12 3c5 5 5 13 0 18 M12 3c-5 5-5 13 0 18" },
    { "terminal", "M5 7l5 5-5 5 M12.500 18H19" },
    { "grille", "M4 4h6v6H4z M14 4h6v6h-6z M4 14h6v6H4z M14 14h6v6h-6z" },
    { "fenetre", "M3 5h18v14H3z M3 9.500h18" },
    { "maj", "M12 4v11 M7 10.500l5 5 5-5 M5 20h14" },
    { "bureau", "M3 5h18v14H3z M7 15h10" },
    { "capture", "M4 8V4h4 M16 4h4v4 M20 16v4h-4 M8 20H4v-4 M9 12h6 M12 9v6" },
    { "retour", "M9 7L4 12l5 5 M4 12h11a5 5 0 0 1 0 10" },
    { "batterie", "M3 8h15v8H3z M21 11v2" },
    { "taches", "M3 12h4l3-8 4 16 3-8h4" },
    { "info", "M12 3a9 9 0 1 0 0 18a9 9 0 0 0 0-18z M12 11v5 M12 7.800v.01" },
    { "appli", "M12 3l8 4.500v9L12 21l-8-4.500v-9z M4 7.500l8 4.500 8-4.500 M12 12v9" },
    { "coller", "M9 4H6v17h12V4h-3 M9 3h6v4H9z" },
    { "trier", "M4 7h16 M7 12h10 M10 17h4" },
    { "copier", "M9 9h11v11H9z M5 15H4V4h11v1" }, { "couper", "M6 4l12 13 M18 4L6 17 M5 17a2.500 2.500 0 1 0 0 5a2.500 2.500 0 0 0 0-5z M19 17a2.500 2.500 0 1 0 0 5a2.500 2.500 0 0 0 0-5z" },
    { "crayon", "M4 20l1-4L16 5l3 3L8 19z M14 7l3 3" }, { "liste", "M8 6h12 M8 12h12 M8 18h12 M4 6v.01 M4 12v.01 M4 18v.01" },
    { "goutte", "M12 3.500c3.500 4.200 6 7.200 6 10.500a6 6 0 0 1-12 0c0-3.300 2.500-6.300 6-10.500z" }, { "points", "M5.500 12v.01 M12 12v.01 M18.500 12v.01" },
    { "moins", "M6 12h12" }, { "carre", "M6 6h12v12H6z" }, { "carres", "M5 9h10v10H5z M9 9V5h10v10h-4" },
    { "video", "M3 6h12v12H3z M15 10.500l6-3.500v10l-6-3.500" }, { "musique", "M9 18V6l10-2v12 M6.500 15.500a2.500 2.500 0 1 0 0 5a2.500 2.500 0 0 0 0-5z M16.500 13.500a2.500 2.500 0 1 0 0 5a2.500 2.500 0 0 0 0-5z" },
    { "document", "M6 3h8l5 5v13H6z M14 3v5h5 M9 13h7 M9 17h5" }, { "disque", "M4 13l3-8h10l3 8v6H4z M4 13h16 M16 16v.01" },
    { "souris", "M12 3a6 6 0 0 0-6 6v6a6 6 0 0 0 12 0V9a6 6 0 0 0-6-6z M12 7v3" }, { "bluetooth", "M7 7.500l10 9L12 21V3l5 4.500-10 9" },
    { "horloge", "M12 3a9 9 0 1 0 0 18a9 9 0 0 0 0-18z M12 7v5l3.500 2" }, { "eclair", "M13 3L5 14h6l-1 7 8-11h-6z" },
    { "sourire", "M12 3a9 9 0 1 0 0 18a9 9 0 0 0 0-18z M8.500 14.500a4.200 4.200 0 0 0 7 0 M9 9.500v.01 M15 9.500v.01" }, { "maison", "M4 11l8-7 8 7 M6 9.500V20h12V9.500 M10 20v-6h4v6" },
    { "zip", "M5 3h14v18H5z M12 3v2 M12 7v2 M12 11v2 M10.500 15h3v3h-3z" }, { "lien", "M10 14a4 4 0 0 0 6 .5l3-3a4 4 0 0 0-5.700-5.700L12 7 M14 10a4 4 0 0 0-6-.5l-3 3a4 4 0 0 0 5.700 5.700L12 17" },
    { "curseur", "M5 3l14 7.500-6 2-2.500 6z" }, { "demarrage", "M12 3c4 2.500 5 7 4 12H8C7 10 8 5.500 12 3z M8 12l-3 4v3l3-2 M16 12l3 4v3l-3-2 M12 18v3 M12 9v.01" }, { "puce", "M7 7h10v10H7z M10 3v4 M14 3v4 M10 17v4 M14 17v4 M3 10h4 M3 14h4 M17 10h4 M17 14h4" },
};

// Lecteur de tracés SVG : M L H V C S A Z, en majuscules et minuscules.
static ComPtr<ID2D1PathGeometry> Lire(const char* d, bool plein = false) {
    ComPtr<ID2D1PathGeometry> g; ComPtr<ID2D1GeometrySink> s;
    g_d2d->CreatePathGeometry(&g); g->Open(&s);
    float x = 0, y = 0, dx = 0, dy = 0, cx = 0, cy = 0; char k = 'M'; bool ouvert = false;
    auto blanc = [&] { while (*d == ' ' || *d == ',') d++; };
    auto num = [&] { blanc(); char* f; float v = strtof(d, &f); if (f == d) f++; d = f; return v; };
    auto drapeau = [&] { blanc(); return *d++ == '1'; };
    auto debut = [&] { if (!ouvert) { s->BeginFigure({ x, y }, plein ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW); dx = x; dy = y; ouvert = true; } };
    for (;;) {
        blanc(); if (!*d) break;
        if (isalpha((unsigned char)*d)) k = *d++;
        bool rel = k >= 'a'; float ox = rel ? x : 0, oy = rel ? y : 0;
        switch (toupper(k)) {
        case 'M': if (ouvert) { s->EndFigure(D2D1_FIGURE_END_OPEN); ouvert = false; } x = ox + num(); y = oy + num(); cx = x; cy = y; k = rel ? 'l' : 'L'; break;
        case 'L': debut(); x = ox + num(); y = oy + num(); s->AddLine({ x, y }); cx = x; cy = y; break;
        case 'H': debut(); x = ox + num(); s->AddLine({ x, y }); cx = x; cy = y; break;
        case 'V': debut(); y = oy + num(); s->AddLine({ x, y }); cx = x; cy = y; break;
        case 'C': case 'S': {
            debut(); float a, b;
            if (toupper(k) == 'C') { a = ox + num(); b = oy + num(); } else { a = 2 * x - cx; b = 2 * y - cy; }
            cx = ox + num(); cy = oy + num(); x = ox + num(); y = oy + num();
            s->AddBezier({ { a, b }, { cx, cy }, { x, y } }); break; }
        case 'A': {
            debut(); float rx = num(), ry = num(), an = num(); bool gr = drapeau(), sens = drapeau(); x = ox + num(); y = oy + num();
            s->AddArc({ { x, y }, { rx, ry }, an, sens ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE, gr ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL });
            cx = x; cy = y; break; }
        case 'Z': if (ouvert) { s->EndFigure(D2D1_FIGURE_END_CLOSED); ouvert = false; } x = dx; y = dy; break;
        default: d++;
        }
    }
    if (ouvert) s->EndFigure(D2D1_FIGURE_END_OPEN);
    s->Close();
    return g;
}

// ── Toile ──
static ComPtr<ID2D1SolidColorBrush> g_pin;
static ID2D1SolidColorBrush* Pin(Coul c) {
    if (!g_pin) g_rt->CreateSolidColorBrush(c, &g_pin); else g_pin->SetColor(c);
    return g_pin.Get();
}
static ComPtr<ID2D1LinearGradientBrush> Degrade(Rf r, float a) {
    D2D1_GRADIENT_STOP st[4];
    for (int i = 0; i < 4; i++) st[i] = { i / 3.f, Fondu(T.acc[i], a) };
    ComPtr<ID2D1GradientStopCollection> sc; ComPtr<ID2D1LinearGradientBrush> b;
    g_rt->CreateGradientStopCollection(st, 4, &sc);
    g_rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ r.left, r.top }, { r.right, r.bottom }), sc.Get(), &b);
    return b;
}
void Toile::Plein(Rf r, float ray, Coul c) {
    if (c.a <= .002f) return;
    if (ray <= 0) rt->FillRectangle(r, Pin(c)); else rt->FillRoundedRectangle({ r, ray, ray }, Pin(c));
}
void Toile::Contour(Rf r, float ray, Coul c, float ep) {
    if (c.a <= .002f) return;
    float d = ep / 2; Rf q{ r.left + d, r.top + d, r.right - d, r.bottom - d };
    rt->DrawRoundedRectangle({ q, ray - d, ray - d }, Pin(c), ep);
}
void Toile::Nacre(Rf r, float ray, float a) { auto b = Degrade(r, a); rt->FillRoundedRectangle({ r, ray, ray }, b.Get()); }
void Toile::Degrade2(Rf r, float ray, Coul x, Coul y) {
    D2D1_GRADIENT_STOP st[] = { { 0, x }, { 1, y } }; ComPtr<ID2D1GradientStopCollection> sc; ComPtr<ID2D1LinearGradientBrush> b; rt->CreateGradientStopCollection(st, 2, &sc);
    rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ r.left, r.top }, { r.right, r.bottom }), sc.Get(), &b); rt->FillRoundedRectangle({ r, ray, ray }, b.Get());
}
void Toile::NacreContour(Rf r, float ray, float a, float ep) {
    auto b = Degrade(r, a); float d = ep / 2;
    rt->DrawRoundedRectangle({ { r.left + d, r.top + d, r.right - d, r.bottom - d }, ray - d, ray - d }, b.Get(), ep);
}
void Toile::Ombre(Rf r, float ray, float t, float a) {
    int n = (int)t;
    for (int i = n; i > 0; i--) {
        float k = 1 - i / t, v = a * k * k * 2 / t;
        rt->FillRoundedRectangle({ { r.left - i, r.top - i + t * .25f, r.right + i, r.bottom + i + t * .25f }, ray + i, ray + i }, Pin(C(0, v)));
    }
}
void Toile::Panneau(Rf r, float ray) {
    Ombre(r, ray, 22, T.clair ? .16f : .42f);
    Plein(r, ray, T.fond);
    Contour(r, ray, T.trait);
    // reflet de nacre, visible seulement sur l'arête du haut
    ComPtr<ID2D1GradientStopCollection> sc; ComPtr<ID2D1LinearGradientBrush> b;
    float f = T.clair ? .9f : .55f;
    D2D1_GRADIENT_STOP st[] = { { 0, Fondu(T.acc[0], 0) }, { .22f, Fondu(T.acc[0], f) }, { .45f, Fondu(T.acc[1], f) }, { .68f, Fondu(T.acc[2], f) }, { 1, Fondu(T.acc[3], 0) } };
    rt->CreateGradientStopCollection(st, 5, &sc);
    rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ r.left + ray, 0 }, { r.right - ray, 0 }), sc.Get(), &b);
    rt->DrawLine({ r.left + ray, r.top + .5f }, { r.right - ray, r.top + .5f }, b.Get(), 1);
}
static ComPtr<IDWriteTextLayout> Mise(const wstring& s, float w, float h, float t, int p, bool lignes) {
    static std::map<int, ComPtr<IDWriteTextFormat>> fs;
    auto& f = fs[(int)(t * 10) * 10 + p / 100];
    if (!f) g_dw->CreateTextFormat(p ? g_police.c_str() : L"Segoe UI Emoji", p ? g_famille.Get() : nullptr, (DWRITE_FONT_WEIGHT)(p ? p : 400), DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, t, L"fr-FR", &f);
    ComPtr<IDWriteTextLayout> l;
    g_dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), f.Get(), std::max(0.f, w), std::max(0.f, h), &l);
    if (!l) return l;
    l->SetWordWrapping(lignes ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    static ComPtr<IDWriteInlineObject> pts;
    if (!pts) g_dw->CreateEllipsisTrimmingSign(f.Get(), &pts);
    DWRITE_TRIMMING tr{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
    l->SetTrimming(&tr, pts.Get());
    return l;
}
void Toile::Texte(const wstring& s, Rf r, float t, int p, Coul c, Alig a, bool lignes) {
    if (s.empty() || c.a < .003f) return;
    auto l = Mise(s, r.right - r.left, r.bottom - r.top, t, p, lignes);
    if (!l) return;
    l->SetTextAlignment(a == Centre ? DWRITE_TEXT_ALIGNMENT_CENTER : a == Droite ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
    l->SetParagraphAlignment(lignes ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR : DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    rt->DrawTextLayout({ r.left, r.top }, l.Get(), Pin(c), (D2D1_DRAW_TEXT_OPTIONS)(D2D1_DRAW_TEXT_OPTIONS_CLIP | 4 /* emojis en couleur */));
}
float Toile::Largeur(const wstring& s, float t, int p) {
    auto l = Mise(s, 9999, 99, t, p, false); DWRITE_TEXT_METRICS m{}; if (l) l->GetMetrics(&m); return ceilf(m.widthIncludingTrailingWhitespace);
}
float Toile::Hauteur(const wstring& s, float t, int p, float w) {
    auto l = Mise(s, w, 9999, t, p, true); DWRITE_TEXT_METRICS m{}; if (l) l->GetMetrics(&m); return ceilf(m.height);
}
void Toile::Icone(const char* nom, float cx, float cy, float t, Coul c, float ep) {
    static std::map<std::string, ComPtr<ID2D1PathGeometry>> g;
    static ComPtr<ID2D1StrokeStyle> st;
    if (!st) g_d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND), nullptr, 0, &st);
    auto& p = g[nom];
    if (!p) for (auto& x : TRACES) if (!strcmp(x.nom, nom)) p = Lire(x.d);
    if (!p) return;
    D2D1_MATRIX_3X2_F m; rt->GetTransform(&m);
    float k = t / 24;
    rt->SetTransform(D2D1::Matrix3x2F::Scale(k, k) * D2D1::Matrix3x2F::Translation(cx - t / 2, cy - t / 2) * m);
    rt->DrawGeometry(p.Get(), Pin(c), ep, st.Get());
    rt->SetTransform(m);
}
void Toile::Tourne(const char* nom, float cx, float cy, float t, Coul c, float ep, float an) { D2D1_MATRIX_3X2_F m; rt->GetTransform(&m); rt->SetTransform(D2D1::Matrix3x2F::Rotation(an, { cx, cy }) * m); Icone(nom, cx, cy, t, c, ep); rt->SetTransform(m); }
void Toile::Image(ID2D1Bitmap* b, Rf r, float a) { if (b) rt->DrawBitmap(b, r, a, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR); }
void Toile::Halo(float cx, float cy, float ray, Coul c) {
    ComPtr<ID2D1GradientStopCollection> sc; ComPtr<ID2D1RadialGradientBrush> b;
    D2D1_GRADIENT_STOP st[] = { { 0, c }, { .5f, Fondu(c, .35f) }, { 1, Fondu(c, 0) } };
    rt->CreateGradientStopCollection(st, 3, &sc);
    rt->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({ cx, cy }, { 0, 0 }, ray, ray), sc.Get(), &b);
    rt->FillEllipse({ { cx, cy }, ray, ray }, b.Get());
}
// Le logo : une coquille en trois couches, posées sur le même point comme les strates de la nacre.
void Toile::Symbole(float cx, float cy, float t, float a, float ph) {
    float R0 = t / 2, bx = cx - R0 * .7071f, by = cy + R0 * .7071f;
    float ray[] = { 1, .70f, .40f };
    for (int i = 0; i < 3; i++) {
        float r = R0 * ray[i], x = bx + r * .7071f, y = by - r * .7071f, an = ph + i * 1.9f + .6f;
        D2D1_POINT_2F p{ x - cosf(an) * r, y - sinf(an) * r }, q{ x + cosf(an) * r, y + sinf(an) * r };
        D2D1_GRADIENT_STOP st[3];
        float al = a * (i == 0 ? .52f : i == 1 ? .74f : 1.f);
        for (int k = 0; k < 3; k++) st[k] = { k / 2.f, Fondu(T.acc[(i + k) % 4], al) };
        ComPtr<ID2D1GradientStopCollection> sc; ComPtr<ID2D1LinearGradientBrush> b;
        rt->CreateGradientStopCollection(st, 3, &sc);
        rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(p, q), sc.Get(), &b);
        rt->FillEllipse({ { x, y }, r, r }, b.Get());
    }
}
static ID2D1StrokeStyle* Rond() { static ComPtr<ID2D1StrokeStyle> st; if (!st) g_d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND), nullptr, 0, &st); return st.Get(); }
void Toile::Forme(const char* d, float x, float y, float k, Coul bord, float ep, float an) {
    auto p = Lire(d, true); D2D1_MATRIX_3X2_F m; rt->GetTransform(&m); rt->SetTransform(D2D1::Matrix3x2F::Rotation(an, { 16, 16 }) * D2D1::Matrix3x2F::Scale(k, k) * D2D1::Matrix3x2F::Translation(x, y) * m);
    auto b = Degrade({ 4, 2, 27, 28 }, 1); rt->DrawGeometry(p.Get(), Pin(bord), ep, Rond()); rt->FillGeometry(p.Get(), b.Get()); rt->SetTransform(m);
}
void Toile::Trait(const char* d, float x, float y, float k, Coul c, float ep) {
    auto p = Lire(d); D2D1_MATRIX_3X2_F m; rt->GetTransform(&m); rt->SetTransform(D2D1::Matrix3x2F::Scale(k, k) * D2D1::Matrix3x2F::Translation(x, y) * m);
    if (c.a > 0) rt->DrawGeometry(p.Get(), Pin(c), ep, Rond()); else { auto b = Degrade({ 5, 5, 27, 27 }, 1); rt->DrawGeometry(p.Get(), b.Get(), ep, Rond()); } rt->SetTransform(m);
}

// ── Icônes Nacre ──
void Toile::ImageDans(ID2D1Bitmap* b, Rf r, float a, float ray) {
    if (!b) return; auto t = b->GetSize(); float k = std::min({ (r.right - r.left) / t.width, (r.bottom - r.top) / t.height, 1.6f }), w = t.width * k, h = t.height * k;
    Rf q = Boite((r.left + r.right - w) / 2, (r.top + r.bottom - h) / 2, w, h);
    if (ray <= 0) { Image(b, q, a); return; }
    ComPtr<ID2D1BitmapBrush> p; rt->CreateBitmapBrush(b, D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR), &p);
    p->SetTransform(D2D1::Matrix3x2F::Scale(k, k) * D2D1::Matrix3x2F::Translation(q.left, q.top)); p->SetOpacity(a); rt->FillRoundedRectangle({ q, ray, ray }, p.Get());
}
void Toile::Dossier(Rf r, const char* e, float a) {
    float w = r.right - r.left, h = r.bottom - r.top, u = w / 48; if (h < w) u = h / 48; float x = (r.left + r.right) / 2 - 24 * u, y = (r.top + r.bottom) / 2 - 24 * u;
    Coul nuit = C(0x0C0E13); Rf dos = Boite(x + 3 * u, y + 11 * u, 42 * u, 29 * u);
    Coul s0 = T.acc[0], s1 = T.acc[1]; T.acc[0] = Entre(s0, nuit, .34f); T.acc[1] = Entre(s1, nuit, .34f); Coul s2 = T.acc[2], s3 = T.acc[3]; T.acc[2] = Entre(s2, nuit, .34f); T.acc[3] = Entre(s3, nuit, .34f);
    Nacre(Boite(x + 3 * u, y + 7 * u, 19 * u, 14 * u), 4.5f * u, a); Nacre(dos, 5 * u, a); T.acc[0] = s0; T.acc[1] = s1; T.acc[2] = s2; T.acc[3] = s3;
    Rf av = Boite(x + 3 * u, y + 16 * u, 42 * u, 25 * u); Nacre(av, 5 * u, a); Plein(Boite(x + 7 * u, y + 16 * u, 34 * u, std::max(1.f, 1.1f * u)), .5f * u, C(0xFFFFFF, .55f * a));
    if (e) Icone(e, x + 24 * u, y + 28.5f * u, 15 * u, C(0x12131A, .62f * a), 2);
}
void Toile::Feuille(Rf r, const wstring& ext, float a) {
    struct { const wchar_t* e; unsigned c; const char* i; } t[] = {
        { L" jpg jpeg png gif bmp webp heic svg psd avif tif tiff ", 0xE88BB5, "image" }, { L" mp4 mkv avi mov webm wmv ", 0x8E7BF0, "video" }, { L" mp3 wav flac ogg m4a aac ", 0xF0A04B, "musique" },
        { L" zip rar 7z tar gz scs cab iso ", 0xD9B23C, "zip" }, { L" pdf ", 0xEF5B5B, "document" }, { L" doc docx odt rtf ", 0x4C8DF0, "document" }, { L" xls xlsx csv ods ", 0x35B57C, "grille" }, { L" ppt pptx ", 0xF07A45, "ecran" },
        { L" html htm url ", 0x37B4D8, "web" }, { L" js ts py lua cpp h c cs java json xml css bat cmd ps1 sh yml yaml rs go ini cfg toml ", 0x4FC3A1, "terminal" }, { L" exe msi dll sys ", 0x8A93AB, "appli" }, { L" ttf otf woff ", 0xA58BE8, "document" } };
    unsigned c = 0x8A93AB; const char* i = "document"; for (auto& x : t) if (wcsstr(x.e, (L" " + ext + L" ").c_str())) { c = x.c; i = x.i; }
    float w = r.right - r.left, h = r.bottom - r.top, u = std::min(w, h) / 48, x = (r.left + r.right) / 2 - 24 * u, y = (r.top + r.bottom) / 2 - 24 * u; Rf q = Boite(x + 8 * u, y + 4 * u, 32 * u, 40 * u);
    Plein(q, 6 * u, T.clair ? C(0xFFFFFF, a) : C(0x232733, a)); Contour(q, 6 * u, T.clair ? C(0x14161E, .14f * a) : C(0xE8ECFF, .16f * a), std::max(1.f, .8f * u)); Coul k = C(c, a);
    if (u < .7f) { Icone(i, x + 24 * u, y + 24 * u, 22 * u, k, 2.4f); return; }
    Icone(i, x + 24 * u, y + 19 * u, 17 * u, k, 1.9f); if (!ext.empty() && ext.size() < 6) { wstring m; for (auto z : ext) m += (wchar_t)towupper(z); Plein(Boite(x + 11 * u, y + 31 * u, 26 * u, 9.5f * u), 3 * u, k); Texte(m, Boite(x + 11 * u, y + 31 * u, 26 * u, 9.5f * u), 7 * u, 750, C(0xFFFFFF, a), Centre); }
}
void Toile::Disque(Rf r, float a) {
    float u = std::min(r.right - r.left, r.bottom - r.top) / 48, x = (r.left + r.right) / 2 - 24 * u, y = (r.top + r.bottom) / 2 - 24 * u; Rf q = Boite(x + 4 * u, y + 13 * u, 40 * u, 23 * u);
    Plein(q, 6 * u, T.clair ? C(0xFFFFFF, a) : C(0x232733, a)); Contour(q, 6 * u, T.clair ? C(0x14161E, .16f * a) : C(0xE8ECFF, .18f * a), std::max(1.f, .8f * u)); Nacre(Boite(x + 9 * u, y + 28 * u, 22 * u, 3 * u), 1.5f * u, a); Plein(Boite(x + 35 * u, y + 27.500f * u, 4 * u, 4 * u), 2 * u, C(0x6FE3A8, a)); Plein(Boite(x + 9 * u, y + 19 * u, 30 * u, 1.5f * u), .7f * u, Fondu(T.doux, .35f * a));
}
const char* EmblemeDossier(const wstring& c);
static ID2D1Bitmap* IconePetite(const wstring& s, float cible);
bool Toile::App(const wstring& s, Rf r, float a) {
    float w = r.right - r.left, u = w / 48; auto tuile = [&](const char* i) { Rf q{ r.left + 3 * u, r.top + 3 * u, r.right - 3 * u, r.bottom - 3 * u }; Nacre(q, 11 * u, a); Icone(i, (r.left + r.right) / 2, (r.top + r.bottom) / 2, 25 * u, Fondu(T.surAccent, a), 1.9f); };
    if (!_wcsicmp(s.c_str(), L"app:Microsoft.Windows.Explorer")) { Dossier(r, nullptr, a); return true; } if (s.rfind(L"app:windows.immersivecontrolpanel", 0) == 0) { tuile("reglages"); return true; } if (s.rfind(L"::{645FF040", 0) == 0) { tuile("corbeille"); return true; } if (s.rfind(L"app:Nacre.Taches", 0) == 0) { tuile("taches"); return true; } if (s.rfind(L"app:Nacre.Images", 0) == 0) { tuile("image"); return true; } if (R.outils && s.rfind(L"app:Microsoft.WindowsCalculator", 0) == 0) { tuile("calcul"); return true; }
    if (s.size() > 3 && s[1] == L':') {           // dossiers et documents : dessinés ; programmes, raccourcis et images : leur vraie icône
        static std::unordered_map<wstring, int> vu; auto i = vu.find(s); if (i == vu.end()) { DWORD t = GetFileAttributesW(s.c_str()); size_t p = s.rfind(L'.'); wstring e = p == wstring::npos || s.find(L'\\', p) != wstring::npos ? L"" : Bas(s.substr(p + 1)); int k = t != INVALID_FILE_ATTRIBUTES && (t & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0; if (!k) { k = 2; for (auto x : { L"exe", L"lnk", L"url", L"ico", L"msi", L"scr", L"appref-ms" }) if (e == x) k = 3; } i = vu.emplace(s, k).first; }
        if (i->second == 1) { Dossier(r, EmblemeDossier(s), a); return true; } if (i->second == 2) { size_t p = s.rfind(L'.'); Feuille(r, p == wstring::npos ? L"" : Bas(s.substr(p + 1)), a); return true; }
    }
    D2D1_MATRIX_3X2_F tr; rt->GetTransform(&tr); if (auto b = IconePetite(s, w * tr._11)) { Image(b, r, a); return true; } return false;
}
void Toile::Decouper(Rf r) { rt->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE); }
void Toile::FinDecouper() { rt->PopAxisAlignedClip(); }

ID2D1DCRenderTarget* RenduBrut() { return g_rt.Get(); }

// ── Images ──
ComPtr<ID2D1Bitmap> BitmapDe(const void* px, int w, int h) {
    ComPtr<ID2D1Bitmap> b;
    if (w > 0 && h > 0) g_rt->CreateBitmap(D2D1::SizeU(w, h), px, w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &b);
    return b;
}
ComPtr<ID2D1Bitmap> BitmapDe(HICON ic) {
    ComPtr<IWICBitmap> w; ComPtr<IWICFormatConverter> c; UINT l = 0, h = 0;
    if (!ic || !g_wic || FAILED(g_wic->CreateBitmapFromHICON(ic, &w))) return nullptr;
    g_wic->CreateFormatConverter(&c);
    if (FAILED(c->Initialize(w.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return nullptr;
    c->GetSize(&l, &h); if (!l || l > 512) return nullptr;
    vector<BYTE> px(l * h * 4);
    c->CopyPixels(nullptr, l * 4, (UINT)px.size(), px.data());
    return BitmapDe(px.data(), l, h);
}

bool PixelsDe(HBITMAP b, vector<uint32_t>& px, int& w, int& h) {
    BITMAP bm; if (!b || !GetObjectW(b, sizeof bm, &bm)) return false; w = bm.bmWidth; h = abs(bm.bmHeight); if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return false; px.resize((size_t)w * h);
    BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32 }; HDC dc = GetDC(nullptr); int n = GetDIBits(dc, b, 0, h, px.data(), &bi, DIB_RGB_COLORS); ReleaseDC(nullptr, dc); if (!n) return false;
    bool al = false, brut = false; for (auto x : px) { uint32_t t = x >> 24; if (t) al = true; if (((x >> 16) & 255) > t + 2 || ((x >> 8) & 255) > t + 2 || (x & 255) > t + 2) brut = true; }
    if (!al) for (auto& x : px) x |= 0xFF000000; else if (brut) for (auto& x : px) { uint32_t t = x >> 24; x = (t << 24) | ((((x >> 16) & 255) * t / 255) << 16) | ((((x >> 8) & 255) * t / 255) << 8) | ((x & 255) * t / 255); }
    return true;
}

// Icônes : un fichier brut par source dans Nacre\icones. S'il manque, le processus outil le crée puis on redessine.
static std::unordered_map<wstring, ComPtr<ID2D1Bitmap>> g_icones;
static std::map<wstring, int> g_manque;
static bool g_outil = false;
static HWND g_boite = nullptr;
static wstring FichierIcone(const wstring& s) { return Donnees() + Format(L"\\icones\\%016llx.bgra", Empreinte(Bas(s))); }
static bool ChargerIcone(const wstring& s, ComPtr<ID2D1Bitmap>& b) {
    std::string d = LireFichier(FichierIcone(s));
    if (d.size() < 8) return false;
    int n = *(const int*)d.data();
    if (n <= 0 || n > 256 || d.size() < 4 + (size_t)n * n * 4) return false;
    b = BitmapDe(d.data() + 4, n, n);
    return true;
}
static void DemanderIcones() {
    if (g_outil || g_manque.empty()) return;
    wstring l; for (auto& m : g_manque) if (m.second < 2) { l += m.first + L"\n"; m.second++; }
    if (l.empty()) return;
    wstring f = Donnees() + Format(L"\\icones\\demande-%u.txt", GetCurrentProcessId());
    EcrireFichier(f, Utf8(l));
    HANDLE h = Lancer(L"--icones \"" + f + L"\"");
    if (!h) return;
    g_outil = true;
    std::thread([h] { WaitForSingleObject(h, 20000); CloseHandle(h); PostMessageW(g_boite, WM_APP + 1, 0, 0); }).detach();
}
ID2D1Bitmap* IconeDe(const wstring& s) {
    if (s.empty()) return nullptr;
    auto i = g_icones.find(s);
    if (i != g_icones.end()) return i->second.Get();
    ComPtr<ID2D1Bitmap> b;
    if (ChargerIcone(s, b)) { g_icones[s] = b; return b.Get(); }
    if (!g_boite) {
        WNDCLASSW c{}; c.lpszClassName = L"Nacre.Icones"; c.hInstance = GetModuleHandleW(nullptr);
        c.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT {
            if (m == WM_APP + 1) {
                g_outil = false;
                for (auto it = g_manque.begin(); it != g_manque.end();) {
                    ComPtr<ID2D1Bitmap> b;
                    if (ChargerIcone(it->first, b)) { g_icones[it->first] = b; it = g_manque.erase(it); } else ++it;
                }
                ToutRedessiner(); DemanderIcones(); return 0;
            }
            if (m == WM_TIMER) { KillTimer(h, 1); DemanderIcones(); return 0; }
            return DefWindowProcW(h, m, w, l);
        };
        RegisterClassW(&c);
        g_boite = CreateWindowW(c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
    }
    if (!g_manque.count(s)) { g_manque[s] = 0; SetTimer(g_boite, 1, 60, nullptr); }
    return nullptr;
}
static std::unordered_map<wstring, ComPtr<ID2D1Bitmap>> g_petites;
// Petites tailles : une version réduite par moyenne, sinon l'icône grésille
static ID2D1Bitmap* IconePetite(const wstring& s, float cible) {
    auto& mem = g_petites; auto g = IconeDe(s); if (!g) return nullptr; int n = (int)g->GetPixelSize().width, f = std::min(8, (int)(n / std::max(4.f, cible) + .15f)); if (f < 2) return g;
    wstring k = s + Format(L"|%d", f); auto i = mem.find(k); if (i != mem.end()) return i->second.Get(); auto d = LireFichier(FichierIcone(s)); int m = n / f; if ((int)d.size() < 4 + n * n * 4 || m < 1) return g;
    auto px = (const uint32_t*)(d.data() + 4); vector<uint32_t> o(m * m); for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) { unsigned q[4]{}; for (int b = 0; b < f; b++) for (int a = 0; a < f; a++) { uint32_t z = px[(y * f + b) * n + x * f + a]; for (int c = 0; c < 4; c++) q[c] += (z >> (8 * c)) & 255; } for (int c = 0; c < 4; c++) o[y * m + x] |= (q[c] / (f * f)) << (8 * c); }
    auto b = BitmapDe(o.data(), m, m); mem[k] = b; return b ? b.Get() : g;
}
void IconesOublier() { g_icones.clear(); g_petites.clear(); g_manque.clear(); }

bool EcrirePng(const wstring& c, const void* px, int w, int h, int pas) {
    ComPtr<IWICStream> s; ComPtr<IWICBitmapEncoder> e; ComPtr<IWICBitmapFrameEncode> f; ComPtr<IWICBitmap> b;
    if (FAILED(g_wic->CreateStream(&s)) || FAILED(s->InitializeFromFilename(c.c_str(), GENERIC_WRITE))) return false;
    g_wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &e); e->Initialize(s.Get(), WICBitmapEncoderNoCache);
    e->CreateNewFrame(&f, nullptr); f->Initialize(nullptr); f->SetSize(w, h);
    g_wic->CreateBitmapFromMemory(w, h, GUID_WICPixelFormat32bppPBGRA, pas, pas * h, (BYTE*)px, &b);
    WICPixelFormatGUID p = GUID_WICPixelFormat32bppBGRA; f->SetPixelFormat(&p);
    return SUCCEEDED(f->WriteSource(b.Get(), nullptr)) && SUCCEEDED(f->Commit()) && SUCCEEDED(e->Commit());
}

// ── Écrans ──
vector<Moniteur> Moniteurs() {
    vector<Moniteur> v;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR h, HDC, LPRECT, LPARAM l) -> BOOL {
        auto& v = *(vector<Moniteur>*)l; MONITORINFOEXW i{}; i.cbSize = sizeof i; GetMonitorInfoW(h, &i);
        HDC dc = CreateICW(L"DISPLAY", i.szDevice, nullptr, nullptr); int d = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96; if (dc) DeleteDC(dc);
        static auto gdpi = (HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*))GetProcAddress(LoadLibraryW(L"shcore.dll"), "GetDpiForMonitor");
        UINT x = d, y; if (gdpi) gdpi(h, 0, &x, &y);
        v.push_back({ h, i.rcMonitor, i.rcWork, x / 96.f, (i.dwFlags & MONITORINFOF_PRIMARY) != 0, _wtoi(i.szDevice + 11), i.szDevice });
        return TRUE;
    }, (LPARAM)&v);
    if (g_ecran >= 0) { vector<Moniteur> s; for (auto& m : v) if (m.num == g_ecran) s.push_back(m); if (!s.empty()) { s[0].principal = true; return s; } }
    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.principal > b.principal; });
    return v;
}
Moniteur MoniteurDe(POINT p) {
    auto v = Moniteurs();
    for (auto& m : v) if (PtInRect(&m.r, p)) return m;
    return v.empty() ? Moniteur{} : v[0];
}

// ── Surface ──
// Un seul tampon de dessin pour toutes les fenêtres, rendu dès que plus rien ne bouge.
static HDC g_dc; static HBITMAP g_bmp; static void* g_px; static int g_bw, g_bh; static HGDIOBJ g_vieux;
static void TamponRendre() { if (g_bmp) { SelectObject(g_dc, g_vieux); DeleteObject(g_bmp); g_bmp = nullptr; g_bw = g_bh = 0; } }
static void Tampon(int w, int h) {
    if (!g_dc) g_dc = CreateCompatibleDC(nullptr);
    if (g_bmp && g_bw == w && g_bh >= h) return;
    TamponRendre();
    BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32 };
    g_bmp = CreateDIBSection(g_dc, &bi, DIB_RGB_COLORS, &g_px, nullptr, 0);
    g_vieux = SelectObject(g_dc, g_bmp); g_bw = w; g_bh = h;
}

Surface::~Surface() {
    g_surfaces.erase(std::remove(g_surfaces.begin(), g_surfaces.end(), this), g_surfaces.end());
    if (h) { SetWindowLongPtrW(h, GWLP_USERDATA, 0); DestroyWindow(h); }
}
void Surface::Creer(DWORD ex) {
    static bool cl = false;
    if (!cl) {
        WNDCLASSEXW c{ sizeof c }; c.style = CS_DBLCLKS; c.lpfnWndProc = Proc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"Nacre.Surface";
        c.hCursor = LoadCursorW(nullptr, IDC_ARROW); c.hIcon = LoadIconW(c.hInstance, MAKEINTRESOURCEW(1)); RegisterClassExW(&c); cl = true;
    }
    if (cadre) {
        topmost = false; h = CreateWindowExW(WS_EX_APPWINDOW | ex, L"Nacre.Surface", Nom(), WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)this); g_surfaces.push_back(this); Habiller(h, true); SetWindowPos(h, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED); return;
    }
    h = CreateWindowExW(WS_EX_LAYERED | (topmost ? WS_EX_TOPMOST : 0) | ex, L"Nacre.Surface", Nom(), WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)this);
    g_surfaces.push_back(this);
}
void Surface::Placer(int x, int y, int w, int ht) { if (cadre && h) { SetWindowPos(h, nullptr, x, y, w, ht, SWP_NOZORDER | SWP_NOACTIVATE); return; } X = x; Y = y; W = w; H = ht; propre = false; }
void Surface::Montrer(bool activer) {
    zones.clear(); survol = appui = 0; souris = { -9999, -9999 };
    if (cadre) { alpha = 1; decal = 0; phase = 0; visible = true; ShowWindow(h, activer ? SW_SHOWNORMAL : SW_SHOWNOACTIVATE); Rendre(); if (activer) { SetForegroundWindow(h); SetFocus(h); } return; }
    alpha = 0; decal = elan; phase = 1; debut = Maintenant(); visible = true;
    Rendre();
    ShowWindow(h, activer ? SW_SHOW : SW_SHOWNOACTIVATE);
    SetWindowPos(h, topmost ? HWND_TOPMOST : HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (activer) { SetForegroundWindow(h); SetFocus(h); }
    SetTimer(h, 1, 10, nullptr);
}
void Surface::Cacher(bool anime) {
    if (!visible || (anime && Partir())) return;
    visible = false;
    if (cadre) { KillTimer(h, 1); ShowWindow(h, SW_HIDE); Ferme(); return; }
    if (anime) { phase = 2; debut = Maintenant(); SetTimer(h, 1, 10, nullptr); }
    else { phase = 0; ShowWindow(h, SW_HIDE); KillTimer(h, 1); }
    Ferme();
}
void Surface::Redessiner() { if (visible && propre) { propre = false; SetTimer(h, 1, 10, nullptr); } }
void BureauRedessiner();
void ToutRedessiner() { for (auto s : g_surfaces) s->Redessiner(); BureauRedessiner(); }

float Surface::Anim(int k, float cible, float v) {
    auto i = anims.find(k);
    if (i == anims.end()) { anims[k] = cible; return cible; }
    float d = cible - i->second;
    if (fabsf(d) < .004f) return i->second = cible;
    bouge = true;
    return i->second += d * (1 - expf(-v * (float)dt));
}
void Surface::Ajouter(int id, Rf r, Fn a, Fn b, Fn c) { zones.push_back({ id, r, std::move(a), std::move(b), std::move(c), {} }); }

void Surface::Boutons(Toile& g, float d, float y, int id) {
    struct { const char* i; Fn f; } b[] = { { "moins", [this] { ShowWindow(h, SW_MINIMIZE); } }, { h && IsZoomed(h) ? "carres" : "carre", [this] { ShowWindow(h, IsZoomed(h) ? SW_RESTORE : SW_MAXIMIZE); } }, { "croix", [this] { PostMessageW(h, WM_CLOSE, 0, 0); } } };
    for (int i = 0; i < 3; i++) { Rf r = Boite(d - (3 - i) * 40, y, 36, 32); float s = Sur(id + i); g.Plein(r, 11, Fondu(i == 2 ? T.rouge : T.plein, s)); g.Icone(b[i].i, r.left + 18, y + 16, i == 1 ? 13.f : 15.f, Entre(T.doux, i == 2 ? C(0xFFFFFF) : T.texte, s), 1.9f); Ajouter(id + i, r, b[i].f); }
}

void Surface::Pousser(bool dessiner) {
    if (cadre) { if (dessiner) { HDC d = GetDC(h); BitBlt(d, 0, 0, W, H, g_dc, 0, 0, SRCCOPY); ReleaseDC(h, d); } return; }
    POINT z{ 0, 0 }, p{ X, Y + (int)(decal * ech) }; SIZE t{ W, H };
    BLENDFUNCTION f{ AC_SRC_OVER, 0, (BYTE)(std::clamp(alpha, 0.f, 1.f) * 255), AC_SRC_ALPHA };
    if (dessiner) UpdateLayeredWindow(h, nullptr, &p, &t, g_dc, &z, 0, &f, ULW_ALPHA);
    else UpdateLayeredWindow(h, nullptr, &p, nullptr, nullptr, nullptr, 0, &f, ULW_ALPHA);
}
void Surface::Rendre() {
    if (W <= 0 || H <= 0) return;
    double m = Maintenant(); dt = dernier ? std::min(.05, m - dernier) : .016; dernier = m;
    Tampon(W, H);
    zones.clear(); bouge = false;
    RECT r{ 0, 0, W, H }; g_rt->BindDC(g_dc, &r);
    g_rt->BeginDraw(); g_rt->SetTransform(D2D1::Matrix3x2F::Scale(ech, ech));
    g_rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); g_rt->Clear(C(0, 0));
    Toile g{ g_rt.Get() };
    Peindre(g);
    g_rt->EndDraw();
    propre = !bouge;
    if (h) Pousser(true);
    if (bouge && h) SetTimer(h, 1, 10, nullptr); else dernier = 0;
}
void Surface::Tick() {
    if (phase) {
        float t = (float)std::min(1., (Maintenant() - debut) / (phase == 1 ? .20 : .12)), e = 1 - powf(1 - t, 3);
        if (phase == 1) { alpha = e; decal = elan * (1 - e); } else { alpha = 1 - e; decal = elan / 2 * e; }
        if (t >= 1) { if (phase == 2) { ShowWindow(h, SW_HIDE); alpha = 1; } phase = 0; }
        if (propre || !visible) Pousser(false);
    }
    if (visible && !propre) Rendre();
    if (!phase && (propre || !visible)) {
        KillTimer(h, 1);
        SetTimer(h, 2, 3000, nullptr);      // puis on rend le tampon
    }
}
bool Surface::Photo(const wstring& c) { alpha = 1; decal = 0; for (int i = 0; i < 40; i++) { dernier = Maintenant() - .05; Rendre(); } GdiFlush(); return EcrirePng(c, g_px, W, H, g_bw * 4); }

bool Surface::PhotoTelle(const wstring& c) { GdiFlush(); return EcrirePng(c, g_px, W, H, g_bw * 4); }

Zone* Surface::Sous(float x, float y) {
    for (int i = (int)zones.size() - 1; i >= 0; i--) { auto& r = zones[i].r; if (x >= r.left && x < r.right && y >= r.top && y < r.bottom) return &zones[i]; }
    return nullptr;
}
LRESULT CALLBACK Surface::Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto s = (Surface*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!s) return DefWindowProcW(h, m, w, l);
    bool fait = false; LRESULT r = s->Message(m, w, l, fait);
    if (fait) return r;
    float x = GET_X_LPARAM(l) / s->ech, y = GET_Y_LPARAM(l) / s->ech;
    if (s->cadre) switch (m) {
    case WM_NCCALCSIZE: if (w) {                  // le contenu monte jusqu'en haut, les bords restent ceux du système (redimensionnement, ombre)
        auto p = (NCCALCSIZE_PARAMS*)l; LONG haut = p->rgrc[0].top; DefWindowProcW(h, m, w, l); UINT d = GetDpiForWindow(h);
        p->rgrc[0].top = haut + (IsZoomed(h) ? GetSystemMetricsForDpi(SM_CYSIZEFRAME, d) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, d) : 0); return 0; } break;
    case WM_NCHITTEST: {
        LRESULT r = DefWindowProcW(h, m, w, l); if (r != HTCLIENT) return r; POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ScreenToClient(h, &p);
        if (!IsZoomed(h) && p.y < 5 * s->ech) return HTTOP; float cx = p.x / s->ech, cy = p.y / s->ech; return !s->Sous(cx, cy) && s->Deplacable(cx, cy) ? HTCAPTION : HTCLIENT; }
    case WM_SIZE: if (w != SIZE_MINIMIZED) { s->W = LOWORD(l); s->H = HIWORD(l); if (s->visible) s->Rendre(); } return 0;
    case WM_PAINT: { PAINTSTRUCT p; BeginPaint(h, &p); EndPaint(h, &p); if (s->visible) s->Rendre(); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_NCACTIVATE: return DefWindowProcW(h, m, w, -1);
    case WM_DPICHANGED: { s->ech = HIWORD(w) / 96.f; auto r = (RECT*)l; SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize = { (int)(s->minL * s->ech), (int)(s->minH * s->ech) }; return 0;
    case WM_SYSCHAR: if (w != VK_SPACE) return 0; break;
    case WM_ACTIVATE: Habiller(h, LOWORD(w) != WA_INACTIVE); s->Redessiner(); break;
    }    switch (m) {
    case WM_TIMER:
        if (w == 1) s->Tick();
        else if (w == 2) { KillTimer(h, 2); bool repos = true; for (auto q : g_surfaces) if (!q->propre && q->visible) repos = false; if (repos) TamponRendre(); }
        return 0;
    case WM_MOUSEMOVE: {
        s->souris = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        if (!s->traque) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h }; TrackMouseEvent(&t); s->traque = true; s->Entre_(); }
        if (s->appui) { for (auto& z : s->zones) if (z.id == s->appui && z.glisse) { auto g = z.glisse; g(x, y); s->Redessiner(); return 0; } }
        auto z = s->Sous(x, y); int id = z ? z->id : 0;
        if (id != s->survol) { s->survol = id; s->Redessiner(); }
        return 0; }
    case WM_MOUSELEAVE: s->traque = false; s->souris = { -9999, -9999 }; if (s->survol) { s->survol = 0; s->Redessiner(); } s->Sorti(); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
        auto z = s->Sous(x, y);
        if (!z && s->Deplacable(x, y)) { ReleaseCapture(); SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); return 0; }
        s->appui = z ? z->id : 0; SetCapture(h);
        if (z && z->glisse) { auto g = z->glisse; g(x, y); }
        s->Redessiner(); return 0; }
    case WM_LBUTTONUP: {
        int a = s->appui; s->appui = 0; if (GetCapture() == h) ReleaseCapture();
        auto z = s->Sous(x, y); s->Redessiner();
        if (z && z->id == a && z->clic) { auto f = z->clic; f(); }
        return 0; }
    case WM_RBUTTONUP: { auto z = s->Sous(x, y); if (z && z->droit) { auto f = z->droit; f(); } return 0; }
    case WM_MBUTTONUP: { auto z = s->Sous(x, y); if (z && z->milieu) { auto f = z->milieu; f(); } return 0; }
    case WM_MOUSEWHEEL: s->Molette(GET_WHEEL_DELTA_WPARAM(w) / 120.f); return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: if (m == WM_SYSKEYDOWN && s->Raccourci((UINT)w)) return 0; if (m == WM_SYSKEYDOWN && (w != VK_F4 || s->cadre)) break; s->Touche((UINT)w); return 0;
    case WM_XBUTTONUP: s->Raccourci(GET_XBUTTON_WPARAM(w) == XBUTTON1 ? VK_BROWSER_BACK : VK_BROWSER_FORWARD); return TRUE;
    case WM_CHAR: s->Car((wchar_t)w); return 0;
    case WM_MOVE: if (!s->phase) { s->X = (short)LOWORD(l); s->Y = (short)HIWORD(l); } return 0;
    case WM_ACTIVATE: s->active = LOWORD(w) != WA_INACTIVE; if (!s->active) s->Perdu(); return 0;
    case WM_MOUSEACTIVATE: if (GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_NOACTIVATE) return MA_NOACTIVATE; break;
    case WM_CLOSE: s->Cacher(); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ── Champ de texte ──
void CopierTexte(const wstring& s) { for (int i = 0; i < 10; i++) { if (OpenClipboard(nullptr)) { EmptyClipboard(); HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (s.size() + 1) * 2); memcpy(GlobalLock(g), s.c_str(), (s.size() + 1) * 2); GlobalUnlock(g); SetClipboardData(CF_UNICODETEXT, g); CloseClipboard(); return; } Sleep(20); } }
wstring TexteCopie() { wstring r; if (!OpenClipboard(nullptr)) return r; if (HANDLE g = GetClipboardData(CF_UNICODETEXT)) if (auto p = (const wchar_t*)GlobalLock(g)) { r = p; GlobalUnlock(g); } CloseClipboard(); return r; }
void Champ::Oter() { int d = std::min(a, b), f = std::max(a, b); t.erase(d, f - d); a = b = d; }
bool Champ::Touche(UINT k) {
    bool maj = GetKeyState(VK_SHIFT) < 0, ctrl = GetKeyState(VK_CONTROL) < 0; int n = (int)t.size();
    auto aller = [&](int p) { b = std::clamp(p, 0, n); if (!maj) a = b; return true; };
    auto mot = [&](int s) { int p = b; while (p + (s < 0 ? -1 : 0) >= 0 && p + (s > 0 ? 0 : -1) < n && p + s >= 0 && p + s <= n) { p += s; if (p <= 0 || p >= n || (!iswalnum(t[p - (s < 0 ? 1 : 0)]))) break; } return p; };
    switch (k) {
    case VK_LEFT: return a != b && !maj ? (b = a = std::min(a, b), true) : aller(ctrl ? mot(-1) : b - 1);
    case VK_RIGHT: return a != b && !maj ? (b = a = std::max(a, b), true) : aller(ctrl ? mot(1) : b + 1);
    case VK_HOME: return aller(0); case VK_END: return aller(n);
    case VK_BACK: if (a == b) a = ctrl ? mot(-1) : std::max(0, b - 1); Oter(); return true;
    case VK_DELETE: if (a == b) a = ctrl ? mot(1) : std::min(n, b + 1); Oter(); return true;
    }
    if (!ctrl || GetKeyState(VK_MENU) < 0) return false;
    if (k == 'A') { a = 0; b = n; return true; }
    if ((k == 'C' || k == 'X') && a != b && !cache) { CopierTexte(t.substr(std::min(a, b), abs(a - b))); if (k == 'X') Oter(); return true; }
    if (k == 'V') { wstring c = TexteCopie(); c.erase(std::remove_if(c.begin(), c.end(), [](wchar_t x) { return x < 32; }), c.end()); if (a != b) Oter(); t.insert(b, c); a = b = b + (int)c.size(); return true; }
    return false;
}
bool Champ::Car(wchar_t c) { if (c < 32 || c == 127) return false; if (a != b) Oter(); t.insert(t.begin() + b, c); a = ++b; return true; }
void Champ::Souris(float x, bool et) { Toile g{ nullptr }; wstring v = Vu(); int m = 0; float d = 1e9f; for (int i = 0; i <= (int)v.size(); i++) { float e = fabsf(g.Largeur(v.substr(0, i), ta, po) - dx - (x - r.left)); if (e < d) { d = e; m = i; } } b = m; if (!et) a = m; }
void Champ::Peindre(Toile& g, Rf q, float taille, int poids, bool actif, const wstring& indice) {
    r = q; ta = taille; po = poids; a = std::clamp(a, 0, (int)t.size()); b = std::clamp(b, 0, (int)t.size()); wstring v = Vu(); float w = q.right - q.left, c = g.Largeur(v.substr(0, b), taille, poids), cy = (q.top + q.bottom) / 2, ht = taille * .72f;
    if (!actif) dx = 0; else { if (c - dx > w - 3) dx = c - w + 3; if (c - dx < 0) dx = c; }
    g.Decouper(q); if (t.empty()) g.Texte(indice, q, taille, poids, T.doux);
    if (actif && a != b) { float d = g.Largeur(v.substr(0, std::min(a, b)), taille, poids), f = g.Largeur(v.substr(0, std::max(a, b)), taille, poids); g.Plein({ q.left + d - dx, cy - ht, q.left + f - dx, cy + ht }, 4, Fondu(T.acc[1], .4f)); }
    g.Texte(v, { q.left - dx, q.top, q.left - dx + std::max(w + dx, g.Largeur(v, taille, poids) + 4), q.bottom }, taille, poids, T.texte); if (actif) g.Nacre({ q.left + c - dx, cy - ht, q.left + c - dx + 1.8f, cy + ht }, 1); g.FinDecouper();
}

// ── Texte sur plusieurs lignes ──
static ComPtr<IDWriteTextLayout> MisePave(const Pave& p) { auto l = Mise(p.t, p.r.right - p.r.left, 99999, p.ta, p.po, true); return l; }
void Pave::Oter() { int d = std::min(a, b), f = std::max(a, b); t.erase(d, f - d); a = b = d; }
void Pave::Ecrire(const wstring& s) { if (a != b) Oter(); wstring c = s.substr(0, std::max(0, maxi - (int)t.size())); t.insert(b, c); a = b = b + (int)c.size(); }
bool Pave::Car(wchar_t c) { if (c == L'\r') c = L'\n'; if ((c < 32 && c != L'\n') || c == 127) return false; Ecrire(wstring(1, c)); return true; }
int Pave::Vers(float x, float y) { auto l = MisePave(*this); BOOL fin = FALSE, dans = FALSE; DWRITE_HIT_TEST_METRICS m{}; if (l) l->HitTestPoint(x, y, &fin, &dans, &m); return std::clamp((int)m.textPosition + (fin ? (int)m.length : 0), 0, (int)t.size()); }
void Pave::Souris(float x, float y, bool et) { b = Vers(x - r.left, y - r.top + dy); if (!et) a = b; }
bool Pave::Touche(UINT k) {
    bool maj = GetKeyState(VK_SHIFT) < 0, ctrl = GetKeyState(VK_CONTROL) < 0; int n = (int)t.size(); auto aller = [&](int p) { b = std::clamp(p, 0, n); if (!maj) a = b; return true; };
    auto mot = [&](int s) { int p = b; do p += s; while (p > 0 && p < n && !(iswspace(t[p - 1]) && !iswspace(t[p]))); return p; };
    auto ligne = [&](int s) { auto l = MisePave(*this); float x = 0, y = 0; DWRITE_HIT_TEST_METRICS m{}; if (l) l->HitTestTextPosition(b, FALSE, &x, &y, &m); if (s < 0 && y < 2) return aller(0); return aller(Vers(x, y + m.height * (s > 0 ? 1.5f : -.5f))); };
    auto bord = [&](bool fin) { if (ctrl) return aller(fin ? n : 0); auto l = MisePave(*this); float x = 0, y = 0; DWRITE_HIT_TEST_METRICS m{}; if (l) l->HitTestTextPosition(b, FALSE, &x, &y, &m); return aller(Vers(fin ? 99999.f : 0, y + m.height / 2)); };
    switch (k) {
    case VK_LEFT: return a != b && !maj ? (b = a = std::min(a, b), true) : aller(ctrl ? mot(-1) : b - 1); case VK_RIGHT: return a != b && !maj ? (b = a = std::max(a, b), true) : aller(ctrl ? mot(1) : b + 1);
    case VK_UP: return ligne(-1); case VK_DOWN: return ligne(1); case VK_HOME: return bord(false); case VK_END: return bord(true);
    case VK_BACK: if (a == b) a = std::clamp(ctrl ? mot(-1) : b - 1, 0, n); Oter(); return true; case VK_DELETE: if (a == b) a = std::clamp(ctrl ? mot(1) : b + 1, 0, n); Oter(); return true; }
    if (!ctrl || GetKeyState(VK_MENU) < 0) return false; if (k == 'A') { a = 0; b = n; return true; } if ((k == 'C' || k == 'X') && a != b) { CopierTexte(t.substr(std::min(a, b), abs(a - b))); if (k == 'X') Oter(); return true; }
    if (k == 'V') { wstring c = TexteCopie(), d; for (auto x : c) if (x >= 32 || x == L'\n') d += x; else if (x == L'\t') d += L' '; Ecrire(d); return true; } return false;
}
void Pave::Molette(float d) { dy = std::clamp(dy - d * 60, 0.f, std::max(0.f, haut - (r.bottom - r.top))); }
void Pave::Peindre(Toile& g, Rf q, float taille, int poids, bool actif, const wstring& indice) {
    bool neuf = b != vu || t.size() != lon; vu = b; lon = t.size(); r = q; ta = taille; po = poids; a = std::clamp(a, 0, (int)t.size()); b = std::clamp(b, 0, (int)t.size()); g.Decouper(q); auto l = MisePave(*this); if (!l) { g.FinDecouper(); return; } DWRITE_TEXT_METRICS tm{}; l->GetMetrics(&tm); haut = tm.height; float x = 0, y = 0, h = q.bottom - q.top; DWRITE_HIT_TEST_METRICS m{}; l->HitTestTextPosition(b, FALSE, &x, &y, &m);
    if (neuf) { if (y - dy + m.height > h) dy = y + m.height - h; if (y < dy) dy = y; } dy = std::clamp(dy, 0.f, std::max(0.f, haut - h)); if (t.empty()) g.Texte(indice, q, taille, poids, T.doux, Gauche, true);
    if (actif && a != b) { UINT32 n = 0; int d = std::min(a, b), f = std::max(a, b); l->HitTestTextRange(d, f - d, 0, 0, nullptr, 0, &n); vector<DWRITE_HIT_TEST_METRICS> v(n); if (n && SUCCEEDED(l->HitTestTextRange(d, f - d, 0, 0, v.data(), n, &n))) for (auto& z : v) g.Plein(Boite(q.left + z.left, q.top + z.top - dy, std::max(4.f, z.width), z.height), 3, Fondu(T.acc[1], .4f)); }
    g.rt->DrawTextLayout({ q.left, q.top - dy }, l.Get(), Pin(T.texte), (D2D1_DRAW_TEXT_OPTIONS)4); if (actif) g.Nacre(Boite(q.left + x, q.top + y - dy + 1, 1.8f, m.height - 2), 1); g.FinDecouper();
}
