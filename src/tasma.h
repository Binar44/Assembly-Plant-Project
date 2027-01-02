#ifndef TASMA_H
#define TASMA_H

#include <signal.h>
#include "common.h"

//Zapamiętuje pamięć dzieloną, zbiór semaforów i kolejkę komunikatów dla taśmy
void tasma_inicjuj(pamiec_wspolna_t *pamiec, int semid, int msqid);

//Kładzie wyrób ze stanowiska na taśmie. Czeka na miejsce (K) i udźwig (M) jedną atomową operacją. Zwraca numer wyrobu, -1 gdy ustawiono *stop
int tasma_poloz(int stanowisko, const volatile sig_atomic_t *stop);

//Zdejmuje najstarszy wyrób z taśmy (Kolejka FIFO), czeka gdy taśma jest pusta. Zwraca 0 po odebraniu wyrobu lub znaczniku końca, -1 gdy był sygnał
int tasma_odbierz(komunikat_tasmy_t *wyrob);

//Dopisuje na koniec taśmy znacznik końca produkcji
void tasma_wyslij_znacznik(void);

//Pracownik kończy pracę, ostatni dopisuje na koniec taśmy znacznik końca, przez co ciężarówki będą mogły jechać nie pełne
void tasma_pracownik_konczy(void);

#endif