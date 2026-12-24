#ifndef PROCES_H
#define PROCES_H

#include <signal.h>
#include "common.h"

typedef struct {
    pamiec_wspolna_t *pamiec;
    int semid;
    int msqid;
} zasoby_t;

//Ustawiana przez SIGTERM - proces ma zakończyć pracę
extern volatile sig_atomic_t proces_stop;

//Wspólny start procesów potomnych - nazwa w komunikatach błędów, sygnały (SIGINT ignorowany, SIGTERM ustawia proces_stop), dołączenie do istniejących zasobów IPC, czas i logger
void proces_inicjuj(const char *rola, const char *kolor, zasoby_t *zasoby);

//Losowa liczba z przedziału [min, max], każdy proces ma własne ziarno
double proces_losuj(double min, double max);

#endif