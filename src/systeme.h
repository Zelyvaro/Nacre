// Ce que la fenêtre des réglages lit et change dans Windows.
#pragma once
#include "interface.h"
struct Ecran_ { wstring dev, nom; int l = 0, h = 0, f = 0; POINT p{}; bool principal = false; vector<std::pair<int, int>> tailles; std::map<std::pair<int, int>, vector<int>> freq; int ech = 100; vector<int> echs; LUID ad{}; UINT32 src = 0; };
vector<Ecran_> Ecrans();
bool EcranMode(const Ecran_& e, int l, int h, int f, bool garder);
void EcranPrincipal(const vector<Ecran_>& v, int i);
LONG EcransPlacer(const vector<Ecran_>& v, const vector<RECT>& ou, bool essai = false);   // 0 si Windows accepte ; essai : rien n'est changé
void EcranEchelle(const Ecran_& e, int pct);

struct Appareil { wstring id, nom; bool choisi; };
vector<Appareil> SonAppareils(bool micro);
void SonChoisir(const wstring& id);
float MicroVolume(float mettre = -1);

struct Carte { wstring nom, ip, desc; bool la, wifi; uint64_t debit; };
vector<Carte> Cartes();
struct Reseau { wstring nom; int force; bool connecte, connu, ferme; };
int WifiLire(vector<Reseau>& v, bool chercher);          // -1 pas de Wi-Fi, 0 bon, sinon erreur de Windows
bool WifiJoindre(const Reseau& r, const wstring& cle);
void WifiQuitter();

struct Bt { wstring id, nom; bool lie, connecte; };
void BtLire(bool chercher, std::function<void(int, vector<Bt>)> fini);   // radio : -1 absente, 0 coupée, 1 allumée
void BtRadio(bool on, Fn fini);
void BtLier(const wstring& id, std::function<bool(wstring)> code, std::function<void(bool)> fini);
void BtOter(const wstring& id, Fn fini);

struct Prog { wstring nom, version, editeur, ligne, icone, store; uint64_t taille; };
vector<Prog> Programmes();
bool Retirer(const Prog& p);
struct Dem { wstring nom, cmd, valeur, sous, icone; bool machine, on; };
vector<Dem> Demarre();
bool DemarreMettre(bool machine, const wstring& sous, const wstring& valeur, bool on);

struct Plan { GUID g; wstring nom; bool actif; };
vector<Plan> Plans();
void PlanMettre(const GUID& g);
DWORD Delai(bool veille);                                 // en secondes, 0 : jamais
void DelaiMettre(bool veille, DWORD s);
vector<std::pair<wstring, wstring>> Machine();
