//parametry.c - Wczytywanie i walidacja parametrów z wiersza poleceń

#include "parametry.h"
#include "blad.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

//Odpowiednik /help dla modułu parametry
static void pokaz_uzycie(const char *program){
    printf("Użycie: %s [opcje]\n", program);
    printf(" -P liczba --- pojemność magazynu w jednostkach (%d..%d, domyślnie %d)\n", P_MIN, P_MAX, P_DOMYSLNE);
    printf(" -K liczba --- limit sztuk na taśmie (%d..%d, domyślnie %d)\n", K_MIN, K_MAX, K_DOMYSLNE);
    printf(" -M liczba --- limit masy na taśmie (%d <= M < %d*K, domyślnie %d)\n", M_MIN, MASA_S2, M_DOMYSLNE);
    printf(" -L liczba --- ładowność ciężarówki w sztukach (%d..%d, domyślnie %d)\n", L_MIN, L_MAX, L_DOMYSLNE);
    printf(" -N liczba --- liczba ciężarówek (%d..%d, domyślnie %d)\n", N_MIN, N_MAX, N_DOMYSLNE);
    printf(" -t liczba --- mnożnik czasu (%.1f..%.0f, domyślnie 1.0)\n", MNOZNIK_MIN / (double)MNOZNIK_SKALA, MNOZNIK_MAX / (double)MNOZNIK_SKALA);
    printf(" -R ---------- wyłącza regułę rezerwy magazynu (tylko do testów zakleszczenia)\n");
    printf(" -C ---------- start bez wczytywania stanu magazynu z pliku (plik jest usuwany)\n");
    printf(" -h ---------- pomoc\n");
}

//Wczytuje liczbę całkowitą z zakresu [min, max], zwraca 0 gdy jest ona poprawna i -1 gdy nie jest poprawna
static int wczytaj_int(const char *nazwa, const char *tekst, int min, int max, int *wynik){
    char *koniec;
    errno = 0;
    long wartosc = strtol(tekst, &koniec, 10);

    if(errno != 0 || koniec == tekst || *koniec != '\0'){
        blad_uzytkownika("parametr %s: \"%s\" nie jest liczbą całkowitą", nazwa, tekst);
        return -1;
    }
    if(wartosc < min || wartosc > max){
        blad_uzytkownika("parametr %s = %ld poza zakresem %d..%d", nazwa, wartosc, min, max);
        return -1;
    }
    *wynik = (int)wartosc;
    return 0;
}

//Wczytuje nowy mnożnik czasu
static int wczytaj_mnoznik(const char *tekst, int *mnoznik_x100){
    char *koniec;
    errno = 0;
    double wartosc = strtod(tekst, &koniec);

    if(errno != 0 || koniec == tekst || *koniec != '\0' || !isfinite(wartosc)){
        blad_uzytkownika("parametr -t: \"%s\" nie jest liczbą", tekst);
        return -1;
    }

    double min = MNOZNIK_MIN / (double)MNOZNIK_SKALA;
    double max = MNOZNIK_MAX / (double)MNOZNIK_SKALA;

    if(wartosc < min || wartosc > max){
        blad_uzytkownika("parametr -t = %g poza zakresem %.1f..%.0f", wartosc, min,max);
        return -1;
    }

    *mnoznik_x100 = (int)(wartosc * MNOZNIK_SKALA + 0.5);
    return 0;
}

//Sprawdza zależności między parametrami
static int sprawdz_zaleznosci(const konfiguracja_t *kfg){
    if(kfg->M < M_MIN || kfg->M >= MASA_S2 * kfg->K){
        blad_uzytkownika("M = %d niezgodne z K = %d: wymagane %d <= M < %d (czyli M < %d*K)", kfg->M, kfg->K, M_MIN, MASA_S2 * kfg->K, MASA_S2);
        return -1;
    }
    return 0;
}

int parametry_wczytaj(int argc, char *argv[], konfiguracja_t *kfg, int *mnoznik_x100){
    //wartości domyślne
    kfg->P = P_DOMYSLNE;
    kfg->K = K_DOMYSLNE;
    kfg->M = M_DOMYSLNE;
    kfg->L = L_DOMYSLNE;
    kfg->N = N_DOMYSLNE;
    kfg->bez_rezerwy = 0;
    kfg->czysty = 0;

    for(int i = 0; i < LICZBA_TYPOW; i++){
        kfg->dostawa_min[i] = DOSTAWA_MIN_DOMYSLNE;
        kfg->dostawa_max[i] = DOSTAWA_MAX_DOMYSLNE;
    }
    for(int i = 0; i < LICZBA_STANOWISK; i++){
        kfg->montaz_min[i] = MONTAZ_MIN_DOMYSLNE;
        kfg->montaz_max[i] = MONTAZ_MAX_DOMYSLNE;
    }

    kfg->rejs_min = REJS_MIN_DOMYSLNE;
    kfg->rejs_max = REJS_MAX_DOMYSLNE;
    *mnoznik_x100 = MNOZNIK_DOMYSLNY;

    int opcja;
    while((opcja = getopt(argc, argv, "P:K:M:L:N:t:RCh")) != -1){
        int blad = 0;
        switch(opcja){
            case 'P': blad = wczytaj_int("-P", optarg, P_MIN, P_MAX, &kfg->P); break;
            case 'K': blad = wczytaj_int("-K", optarg, K_MIN, K_MAX, &kfg->K); break;
            case 'M': blad = wczytaj_int("-M", optarg, M_MIN, M_MAX, &kfg->M); break;
            case 'L': blad = wczytaj_int("-L", optarg, L_MIN, L_MAX, &kfg->L); break;
            case 'N': blad = wczytaj_int("-N", optarg, N_MIN, N_MAX, &kfg->N); break;
            case 't': blad = wczytaj_mnoznik(optarg, mnoznik_x100); break;
            case 'R': kfg->bez_rezerwy = 1; break;
            case 'C': kfg->czysty = 1; break;
            case 'h': pokaz_uzycie(argv[0]); return 1;
            default: //Bez wyświetlania błędu, bo getopt sam wypisał
                pokaz_uzycie(argv[0]);
                return -1;
        }
        if(blad){
            return -1;
        }
    }
    if(optind < argc){
        blad_uzytkownika("nieoczekiwany argument \"%s\"", argv[optind]);
        return -1;
    }
    return sprawdz_zaleznosci(kfg);
}