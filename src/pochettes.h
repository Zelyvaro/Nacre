// Dossiers d'icônes, communs au bureau, à la barre et au menu. Rien n'est déplacé sur le disque.
#pragma once
#include "interface.h"

struct Pochette {
    wstring id, nom; wchar_t lieu = L'b';         // b : bureau (chemins), m : barre et menu (apps)
    int teinte = 0; bool grande = false; vector<wstring> cles;
    wstring Cle() const { return L"pochette:" + id; }
};
extern vector<Pochette> g_poch;
inline bool EstPochette(const wstring& c) { return c.rfind(L"pochette:", 0) == 0; }
void PochettesLire();
void PochettesEcrire();
Pochette* PochetteDe(const wstring& cle);
vector<wstring> PochetteMembres(const Pochette& p);           // ceux qui existent encore
wstring PochetteSource(const Pochette& p, const wstring& membre);
vector<wstring> PochetteSources(const Pochette& p);
// Sur le bureau, un dossier peut en contenir d'autres : sa clé est alors un membre comme un autre.
vector<wstring> PochetteFichiers(const Pochette& p);          // tout ce qu'il y a dedans, sous-dossiers compris
Pochette* PochetteParent(const wstring& membre);              // le dossier où il est rangé, ou rien
wstring PochetteRacine(const wstring& cle);                   // celui qui est posé sur le bureau

// Celles-ci écrivent, puis on appelle PochettesChange()
wstring PochetteReunir(wchar_t lieu, const wstring& cible, const vector<wstring>& quoi, bool fondre = false);   // rend la clé du dossier ; fondre : les dossiers réunis n'en font plus qu'un
void PochetteSortir(const wstring& cle, const wstring& membre, int place = -1);
void PochetteRemonter(const wstring& cle, const wstring& membre);   // un cran plus haut : le dossier parent, sinon le bureau
void PochetteSeparer(const wstring& cle);
void PochetteRenommerCle(const wstring& avant, const wstring& apres);
void PochettesChange();

bool Epinglee(const wstring& id);                             // dans la barre, ou dans un de ses dossiers
void Desepingler(const wstring& id);
void EpinglerA(const wstring& id, const wstring& dePochette, int place);

static constexpr int NB_TEINTES = 8;
void TeinteDe(int t, Coul& a, Coul& b);
void PeindrePochette(Toile& g, Rf r, const vector<wstring>& src, int teinte, bool surFond, float a = 1, float ouv = 0);
bool PeindreMembre(Toile& g, const wstring& source, Rf r, bool surFond, float a = 1);   // une icône, ou un dossier en miniature
Rf MiniDe(Rf r, int i, int k, int n = 99);                    // n icônes en tout : une rangée seule est centrée
void PochetteOuvrir(const wstring& cle, RECT origine, bool auDessus, bool renommer = false);   // origine : la tuile, en pixels de l'écran
void PochetteMenu(const wstring& cle, int x, int y, RECT origine, bool auDessus);
wstring GenreDe(const wstring& nom, const wstring& chemin);

// Ce qu'on tient sous la souris
void FantomeMontrer(const vector<wstring>& sources, int n, const vector<POINT>& places = {});   // places : centre de chaque icône par rapport à la souris
void FantomeSerrer(bool oui);                                 // au-dessus d'un dossier, les icônes se rassemblent
void FantomeSuivre();
void FantomeCacher();
bool FantomeLa();

// Côté bureau
void BureauVers(const wstring& chemin, const wstring& comme);  // prendra la place de cet élément
void BureauJeter(const vector<wstring>& chemins);              // vers la corbeille
void BureauDemanderJeter(const wstring& cle, POINT p);
void BureauFormat(const wstring& cle, bool grande);
void BureauTirerMembre(const wstring& cle, const wstring& membre);
void BureauRenommerMembre(const wstring& cle, const wstring& membre);
// Côté barre et menu : vrai si le point est dessus
bool BarreDeposer(POINT p, const wstring& id, const wstring& dePochette);
void BarreViser(POINT p);
bool MenuDeposer(POINT p, const wstring& id, const wstring& dePochette);
