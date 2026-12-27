// Nacre : dessin (Direct2D au processeur, aucune carte graphique) et fenêtres à zones.
#pragma once
#include "base.h"

using Coul = D2D1_COLOR_F;
using Rf = D2D1_RECT_F;
inline Coul C(unsigned rgb, float a = 1) { return D2D1::ColorF(rgb, a); }
inline Rf Boite(float x, float y, float w, float h) { return { x, y, x + w, y + h }; }
inline Coul Fondu(Coul c, float a) { c.a *= a; return c; }
inline Coul Entre(Coul a, Coul b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t }; }

struct Theme {
    bool clair = false;
    Coul fond, carte, plein, appui, trait, texte, doux, rouge;
    Coul acc[4];                       // dégradé d'accent
    Coul surAccent;                    // texte posé sur l'accent
    void Charger();
};
extern Theme T;

enum Alig { Gauche, Centre, Droite };

struct Toile {
    ID2D1DCRenderTarget* rt;
    void Plein(Rf r, float ray, Coul c);
    void Contour(Rf r, float ray, Coul c, float ep = 1);
    void Nacre(Rf r, float ray, float a = 1);                    // rempli avec le dégradé d'accent
    void Degrade2(Rf r, float ray, Coul a, Coul b);              // dégradé de deux couleurs, en diagonale
    void NacreContour(Rf r, float ray, float a = 1, float ep = 1);
    void Panneau(Rf r, float ray);                               // surface standard : ombre, fond, liseré
    void Ombre(Rf r, float ray, float taille, float a);
    void Texte(const wstring& s, Rf r, float taille, int poids, Coul c, Alig a = Gauche, bool lignes = false);
    float Largeur(const wstring& s, float taille, int poids);
    float Hauteur(const wstring& s, float taille, int poids, float largeur);
    void Icone(const char* nom, float cx, float cy, float taille, Coul c, float ep = 1.75f);
    void Tourne(const char* nom, float cx, float cy, float taille, Coul c, float ep, float angle);
    void Image(ID2D1Bitmap* b, Rf r, float a = 1);
    void Symbole(float cx, float cy, float taille, float a = 1, float t = 0);  // le logo
    void Dossier(Rf r, const char* embleme = nullptr, float a = 1);   // icône de dossier Nacre
    void Feuille(Rf r, const wstring& ext, float a = 1);              // icône de fichier, selon son extension
    void Disque(Rf r, float a = 1);
    bool App(const wstring& source, Rf r, float a = 1);               // icône d'une app ou d'un fichier ; faux si elle n'est pas prête
    void ImageDans(ID2D1Bitmap* b, Rf r, float a = 1, float ray = 0); // garde les proportions
    void Forme(const char* d, float x, float y, float k, Coul bord, float ep, float angle);   // tracé rempli d'accent, cerné
    void Trait(const char* d, float x, float y, float k, Coul c, float ep);                   // transparent : dégradé d'accent
    void Halo(float cx, float cy, float ray, Coul c);
    void Decouper(Rf r);
    void FinDecouper();
};

struct Zone {
    int id; Rf r; Fn clic, droit, milieu;
    std::function<void(float, float)> glisse;     // appelé pendant l'appui (curseurs)
};

// Échap pour une fenêtre sans clavier, regardée de temps en temps : un appui bref entre deux regards compte aussi. À appeler une fois à l'ouverture.
inline bool EchapVu() { return (GetAsyncKeyState(VK_ESCAPE) & 0x8001) != 0; }
struct Surface {
    HWND h = nullptr;
    int X = 0, Y = 0, W = 0, H = 0;               // pixels
    float ech = 1;                                // échelle de l'écran
    bool visible = false, topmost = true, active = false;
    float alpha = 1, decal = 0, elan = 12;        // animation d'ouverture ; elan : de combien elle monte
    bool cadre = false;                           // vraie fenêtre : bords, agrandissement, place dans la barre
    float minL = 520, minH = 360;
    vector<Zone> zones;
    int survol = 0, appui = 0;
    POINT souris{ -9999, -9999 };
    std::unordered_map<int, float> anims;
    bool bouge = false, propre = true;
    double dt = 0.016, dernier = 0;
    int phase = 0; double debut = 0;              // 1 ouverture, 2 fermeture

    virtual ~Surface();
    virtual void Peindre(Toile& g) = 0;
    virtual const wchar_t* Nom() { return L"Nacre"; }
    virtual void Touche(UINT) {}
    virtual void Car(wchar_t) {}
    virtual bool Raccourci(UINT) { return false; }   // Alt + touche, boutons latéraux de la souris
    virtual void Molette(float) {}
    virtual void Perdu() {}                       // la fenêtre n'est plus au premier plan
    virtual void Sorti() {}                       // la souris est sortie
    virtual void Entre_() {}
    virtual void Ferme() {}
    virtual bool Partir() { return false; }       // vrai : la surface joue sa propre fermeture
    virtual bool Deplacable(float, float) { return false; }
    virtual LRESULT Message(UINT, WPARAM, LPARAM, bool&) { return 0; }

    void Creer(DWORD exstyle = 0);
    void Boutons(Toile& g, float droite, float y, int id);   // réduire, agrandir, fermer
    void Placer(int x, int y, int w, int h);      // pixels
    void Montrer(bool activer);                   // avec animation
    void Cacher(bool anime = true);
    void Redessiner();                            // au prochain tour
    void Rendre();                                // tout de suite
    bool Photo(const wstring& png);
    bool PhotoTelle(const wstring& png);          // le dernier dessin, sans le refaire
    void Bouger(int x, int y) { X = x; Y = y; Pousser(false); }
    float Anim(int cle, float cible, float vitesse = 14);
    float Sur(int id) { return Anim(id, survol == id ? 1.f : 0.f); }
    void Ajouter(int id, Rf r, Fn clic, Fn droit = {}, Fn milieu = {});
    float L() const { return W / ech; }
    float Ha() const { return H / ech; }
    POINT Ecran(float x, float y) const { return { X + (int)(x * ech), Y + (int)(y * ech) }; }
    void Tick();
private:
    static LRESULT CALLBACK Proc(HWND, UINT, WPARAM, LPARAM);
    Zone* Sous(float x, float y);
    void Pousser(bool dessiner);
    bool traque = false;
};

// Champ de texte : curseur, sélection, copier-coller.
struct Champ {
    wstring t; int a = 0, b = 0; float dx = 0; bool cache = false; Rf r{};
    void Mettre(const wstring& s, bool tout = true) { t = s; a = tout ? 0 : (int)s.size(); b = (int)s.size(); dx = 0; }
    bool Touche(UINT k);                          // vrai si la touche a servi
    bool Car(wchar_t c);
    void Peindre(Toile& g, Rf r, float taille, int poids, bool actif, const wstring& indice = L"");
    void Souris(float x, bool etendre);
private:
    float ta = 14; int po = 500; wstring Vu() const { return cache ? wstring(t.size(), L'•') : t; } void Oter();
};
// Texte sur plusieurs lignes, qui défile dans son cadre.
struct Pave {
    wstring t; int a = 0, b = 0, maxi = 1500; float dy = 0, haut = 0, ta = 14; int po = 500; Rf r{};
    bool Touche(UINT k); bool Car(wchar_t c); void Ecrire(const wstring& s); void Molette(float d);
    void Peindre(Toile& g, Rf r, float taille, int poids, bool actif, const wstring& indice = L""); void Souris(float x, float y, bool etendre);
private:
    int vu = -1; size_t lon = 0; void Oter(); int Vers(float x, float y);
};
void CopierTexte(const wstring& s);
wstring TexteCopie();

void DessinDebut();
double Maintenant();
extern ComPtr<IDWriteFactory> g_dw;
extern ComPtr<IWICImagingFactory> g_wic;
ComPtr<ID2D1Bitmap> BitmapDe(const void* bgra, int w, int h);   // prémultiplié
ComPtr<ID2D1Bitmap> BitmapDe(HICON ic);
bool PixelsDe(HBITMAP b, vector<uint32_t>& px, int& w, int& h);   // prémultiplié, transparence réparée si besoin
void Habiller(HWND h, bool devant);                               // cadre d'une fenêtre aux couleurs de Nacre
// Icône d'une app ou d'un fichier : nulle tant qu'elle n'est pas prête, le processus outil la prépare.
ID2D1Bitmap* IconeDe(const wstring& source);
void IconesOublier();
void ToutRedessiner();
bool EcrirePng(const wstring& c, const void* bgra, int w, int h, int pas);

struct Moniteur { HMONITOR h; RECT r, travail; float ech; bool principal; int num; wstring nom; };
vector<Moniteur> Moniteurs();
Moniteur MoniteurDe(POINT p);
