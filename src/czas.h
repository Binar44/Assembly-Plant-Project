#ifndef CZAS_H
#define CZAS_H

#include <signal.h>
#include "common.h"

//Zapamiętuje pamięć dzieloną z mnożnikiem czasu i chwilą startu symulacji
void czas_inicjuj(const pamiec_wspolna_t *pamiec);

//Czas symulacji w sekundach od startu (czas rzeczywisty razy mnożnik)
double czas_symulacji(void);

//Czeka `sekundy` czasu symulacji (sekundy / mnożnik), zwraca 0 po upływie czasu, -1 gdy w trakcie czekania ustawiono *stop (stop może być NULL)
int spij_sym(double sekundy, const volatile sig_atomic_t *stop);

#endif