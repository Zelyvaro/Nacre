// Apps du Store sans explorer.exe.
#pragma once
#include "base.h"
void CoquilleDebut();                                    // interface : tient la fenêtre du bureau tant que le service ne tourne pas
int HoteApplis();                                        // processus du service, ne rend la main qu'à la fin
bool ApplisPretes(int ms);                               // démarre le service au besoin
void ApplisFin();                                        // avant de rendre la place à Windows
bool EstPaquet(const wstring& id);                       // « Famille_xxx!App »
HRESULT LancerPaquet(const wstring& id, const wstring& args);
