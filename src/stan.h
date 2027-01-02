#ifndef STAN_H
#define STAN_H

#include "common.h"

//Zapisuje stan magazynu do pliku
void stan_zapisz(const pamiec_wspolna_t *pamiec);

//Wczytuje stan magazynu z pliku, sprawdza go, usuwa plik, zwraca 1 gdy wczytano, 0 gdy pliku nie ma, -1 gdy plik jest niepoprawny
int stan_wczytaj(pamiec_wspolna_t *pamiec);

//Usuwa plik stanu, jeśli istnieje
void stan_usun(void);

#endif