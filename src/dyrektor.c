// dyrektor.c - proces nadrzedny symulacji montowni

#include <stdio.h>
#include "common.h"

int main(void)
{
    printf("Montownia: Dyrektor (szkielet)\n");
    printf("masa wyrobu S1 = %d, S2 = %d\n", MASA_S1, MASA_S2);
    printf("minimalna pojemnosc magazynu P_MIN = %d\n", P_MIN);
    printf("rozmiar pamieci wspolnej: %zu bajtow, semaforow: %d\n", sizeof(pamiec_wspolna_t), LICZBA_SEM);
    printf("rozmiar komunikatu tasmy (bez mtype): %zu bajtow\n", ROZMIAR_KOMUNIKATU);
    return 0;
}