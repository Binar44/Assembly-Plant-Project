#ifndef MAGAZYN_H
#define MAGAZYN_H

#include <signal.h>
#include "common.h"

//Zapamiętuje pamięć dzieloną i zbiór semaforów magazynu
void magazyn_inicjuj(pamiec_wspolna_t *pamiec, int semid);

//Dostawa jednej sztuki podzespołu typu `typ`. Czeka, aż reguła rezerwy pozwoli ją przyjąć, zwraca 0 gdy przyjęto, -1 gdy magazyn jest zamknięty dla dostaw lub ustawiono *stop
int magazyn_dostarcz(int typ, const volatile sig_atomic_t *stop);

//Pobiera komplet podzespołów dla stanowiska danego stanowiska, wszystkie naraz, czeka na brakujące, zwraca 0 gdy pobrano, -1 gdy coś przeszkadza (magazyn zamknięty lub ustawiono *stop)
int magazyn_pobierz_komplet(int stanowisko, const volatile sig_atomic_t *stop);

//Zamyka magazyn dla dostaw (polecenie 1) i budzi wszystkich oczekujących
void magazyn_zamknij_dostawy(void);

//Budzi wszystkich oczekujących, żeby sprawdzili flagi
void magazyn_obudz_wszystkich(void);

#endif