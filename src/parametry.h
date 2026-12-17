#ifndef PARAMETRY_H
#define PARAMETRY_H

#include "common.h"

//Wczytuje parametry z wiersza poleceń i je waliduje, zwraca 0 gdy parametry są poprawne, -1 gdy jest błąd i 1 gdy wpisano -h
int parametry_wczytaj(int argc, char *argv[], konfiguracja_t *kfg, int *mnoznik_x100);

#endif