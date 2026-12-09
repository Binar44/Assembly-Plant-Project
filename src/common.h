/* common.h - plik wspólny dla wszystkich skryptów zawierający definicje dla projektu */

#ifndef COMMON_H
#define COMMON_H

#include <signal.h>
#include <sys/types.h>
#include <time.h>

// ----- Podzespoły i wyroby -----

#define LICZBA_TYPOW 4
enum { P1 = 0, P2 = 1, P3 = 2, P4 = 3 };

//ilość zajmowanego miejsca dla każdego z podzespołów
#define ROZMIAR_P1 1
#define ROZMIAR_P2 2
#define ROZMIAR_P3 3
#define ROZMIAR_P4 3

#define LICZBA_STANOWISK 2
enum { S1 = 0, S2 = 1 };

#define MASA_S1 (ROZMIAR_P1 + ROZMIAR_P2 + ROZMIAR_P3)
#define MASA_S2 (ROZMIAR_P2 + ROZMIAR_P3 + ROZMIAR_P4)

static const int ROZMIAR_PODZESPOLU[LICZBA_TYPOW] = { ROZMIAR_P1, ROZMIAR_P2, ROZMIAR_P3, ROZMIAR_P4 };

static const int MASA_WYROBU[LICZBA_STANOWISK] = { MASA_S1, MASA_S2 };

//ile sztuk danego typu zużywa jeden wyrób w każdym ze stanowisk
static const int KOMPLET[LICZBA_STANOWISK][LICZBA_TYPOW] = {
    { 1, 1, 1, 0 }, //S1 = P1 + P2 + P3
    { 0, 1, 1, 1 }, //S2 = P2 + P3 + P4
};

// ----- Limity i wartości domyślne -----

#define P_MIN (ROZMIAR_P1 + ROZMIAR_P2 + ROZMIAR_P3 + ROZMIAR_P4) //9
#define P_MAX 10000
#define K_MIN 2 //dla K=1 nie da się spełnić 8 <= M < 8K
#define K_MAX 1000
#define M_MIN MASA_S2
#define M_MAX 32767 //maksymalna wartość semafora SysV
#define L_MIN 1
#define L_MAX 1000
#define N_MIN 1
#define N_MAX 10

#define MNOZNIK_SKALA 100 //mnożnik czasu trzymany jako liczba całkowita w setnych
#define MNOZNIK_MIN 10 //0,1x
#define MNOZNIK_MAX 10000 //100x

#define P_DOMYSLNE 40
#define K_DOMYSLNE 10
#define M_DOMYSLNE 70
#define L_DOMYSLNE 6
#define N_DOMYSLNE 3

// ----- Konfiguracja (czasy w sekundach, czas bazowy przed skalowaniem) -----

typedef struct {
    int P, K, M, L, N;
    double dostawa_min[LICZBA_TYPOW], dostawa_max[LICZBA_TYPOW];
    double montaz_min[LICZBA_STANOWISK], montaz_max[LICZBA_STANOWISK];
    double rejs_min, rejs_max;
} konfiguracja_t;

#endif