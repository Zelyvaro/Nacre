// L'île : musique, minuteurs, micro et caméra, volume, en haut de l'écran principal.
#pragma once
#include "interface.h"
void IleDebut();
void IleRefaire();                                       // écrans ou réglages changés
void IleEffacer(bool oui);                               // laisser la place aux dispositions
void IleVoir();                                          // chaque seconde, et quand une fenêtre passe devant
bool IleDire(const char* icone, const wstring& texte, float niveau);   // volume : faux si l'île ne peut pas le montrer
void MinuteurAjouter(int secondes);
void ChronoBasculer();
bool ChronoLa();
wstring DureeTexte(int secondes);
void PhotosIle(const wstring& dossier);
