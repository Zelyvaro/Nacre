// Apps du Store sans explorer.exe.
#pragma once
#include "base.h"
void CoquilleDebut();                                    // interface : tient la fenêtre du bureau tant que le service ne tourne pas
int HoteApplis();                                        // processus du service, ne rend la main qu'à la fin
bool ApplisPretes(int ms);                               // démarre le service au besoin
void ApplisFin();                                        // avant de rendre la place à Windows
bool EstPaquet(const wstring& id);                       // « Famille_xxx!App »
wstring CheminPaquet(const wstring& id);                 // son programme, dans WindowsApps
wstring AppDuRaccourci(const wstring& lnk);              // raccourci vers une app du menu Démarrer : son identifiant
HRESULT LancerPaquet(const wstring& id, const wstring& args, const wstring& fichier = L"");
wstring AppDuFichier(wstring& f);                        // identifiant de l'app associée ; un raccourci est remplacé par ce qu'il vise
