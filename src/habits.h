// Ce que Nacre change dans Windows lui-même : police, icônes, sons, verrouillage. Chaque valeur d'origine est gardée, puis rendue.
#pragma once
#include "base.h"
int HabitsPoser();                     // réglages du compte, sans droits particuliers (processus court : --habits)
int HabitsRendre();
int CoeurPoser(); int CoeurRendre();   // tout l'ordinateur, administrateur (--coeur poser|rendre)
bool CoeurLa();                        // déjà posé
bool CoeurAttend();                    // posé, mais Windows n'a pas redémarré depuis
bool CoeurDemander(bool poser, HWND h);   // demande les droits, attend la fin
void PhotosHabits(const wstring& d);
