// Installation, retour à Windows, bascule.
#pragma once
#include "dessin.h"
#define CLE_NACRE L"Software\\Nacre"
#define CLE_LOGON L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon"
#define CLE_RETRAIT L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Nacre"
enum { SORTIE_WINDOWS = 77, SORTIE_RELANCE = 78 };
bool EstShell();                                  // Nacre est l'interface de ce compte
bool EnMarche();                                  // Nacre tient l'écran en ce moment
void PoserShell(bool oui);                        // registre : qui ouvre la session
wstring PoserFichiers();                          // copie, raccourci, désinstallation ; texte d'erreur sinon
bool BasculerVersNacre();                         // ferme l'explorateur, lance Nacre, sans fermer la session
void BasculerVersWindows();
HANDLE ExplorateurLancer(std::function<void(DWORD)> pendant);   // `pendant` tourne tant que l'inscription de Nacre est retirée
void ExplorateurQuitter(HANDLE p, DWORD pid);
bool ArreterInterface(int code);
int FenetrePose(int mode);                        // 0 installer, 1 mise à jour, 2 retirer
int FenetreReglages(const wstring& page);
int PhotosPose(const wstring& d);
int MajChercher(bool dire);
void FondNacre(const wstring& nom, int w, int h, uint32_t* px);
