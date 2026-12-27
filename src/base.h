// Nacre : socle commun (Windows, texte, fichiers, réglages, journal).
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <ole2.h>
#include <shellapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <dwmapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include "version.h"

using Microsoft::WRL::ComPtr;
using std::wstring;
using std::vector;
using Fn = std::function<void()>;

// ── Texte et fichiers ──
wstring Bas(wstring s);                                  // minuscules
wstring SansAccent(const wstring& s);                    // pour la recherche
std::string Utf8(const wstring& s);
wstring Utf16(const std::string& s);
vector<wstring> Couper(const wstring& s, wchar_t c);
wstring Format(const wchar_t* f, ...);
wstring NomDe(const wstring& chemin);                    // nom de fichier
wstring DossierDe(const wstring& chemin);
bool Existe(const wstring& chemin);
std::string LireFichier(const wstring& chemin);
bool EcrireFichier(const wstring& chemin, const std::string& s);
uint64_t Empreinte(const wstring& s);
wstring Env(const wchar_t* nom);

// ── Lieux ──
wstring Donnees();                                       // %LOCALAPPDATA%\Nacre, ou NACRE_DATA pour les essais
wstring MonExe();
wstring DossierPose();                                   // %LOCALAPPDATA%\Programs\Nacre
void Journal(const wchar_t* f, ...);

// ── Registre ──
wstring RegLire(HKEY racine, const wchar_t* cle, const wchar_t* nom, const wchar_t* defaut = L"");
DWORD RegNombre(HKEY racine, const wchar_t* cle, const wchar_t* nom, DWORD defaut = 0);
bool RegEcrire(HKEY racine, const wchar_t* cle, const wchar_t* nom, const wstring& v);
bool RegEcrire(HKEY racine, const wchar_t* cle, const wchar_t* nom, DWORD v);
void RegEffacer(HKEY racine, const wchar_t* cle, const wchar_t* nom);

// ── Processus ──
HANDLE Lancer(const wstring& args, bool cache = false);  // relance Nacre.exe avec des arguments
void Outil(const wstring& args);                         // idem, sans suivre
wstring CheminDuProcessus(DWORD pid);
void Ouvrir(const wstring& cible, const wstring& args = L"");
bool CheminDeJeu(const wstring& exe);                    // en minuscules : rangé dans une bibliothèque de jeux
bool ExeDeJeu(const wstring& chemin);                   // jeu connu, ou rangé dans une bibliothèque de jeux
wstring JeuEnCours();                                    // nom du jeu ouvert, vide sinon

// ── Réglages ──
struct Reglages {
    wstring theme = L"nuit";          // nuit, perle
    wstring accent = L"nacre";        // nacre, corail, menthe, ciel, citron, craie
    int taille = 48;                  // hauteur de la barre : 42, 48, 56
    bool cacher = false;              // barre qui se range
    wstring autres = L"complete";     // autres écrans : complete, simple, aucune
    wstring fond = L"nacre:abysse";   // nacre:<nom>, windows, ou un chemin d'image
    bool icones = true;               // icônes du bureau
    bool secondes = false;
    bool avis = true;                 // notifications
    bool maj = true;                  // mises à jour automatiques
    bool cadres = true;               // fenêtres de toutes les apps, couleur d'accent
    bool curseurs = true;
    bool fichiers = true;             // dossiers ouverts dans l'explorateur de Nacre
    bool presse = true;               // historique du presse-papiers
    bool options = true;              // clic droit : tout le menu de Windows tout de suite
    bool dispo = true;                // plans de fenêtres en haut de l'écran
    bool ile = true;                  // l'île, en haut de l'écran principal
    bool ileJeu = true;               // la garder par-dessus un jeu quand de la musique joue
    bool police = true, sons = true, verrou = true, emblemes = true;   // habillage de tout le compte (habits.cpp)
    bool outils = true;               // tâches, calculatrice et images de Nacre à la place de celles de Windows
    std::map<wstring, wstring> fonds; // fond propre à un écran (identité de l'écran, en minuscules)
    vector<wstring> epingles;
    void Lire();
    void Ecrire() const;
};
extern Reglages R;
extern bool g_essai;                  // essai à côté de Windows : rien n'est pris au système
extern int g_ecran;                   // essai : n'utiliser que cet écran (numéro), -1 sinon
