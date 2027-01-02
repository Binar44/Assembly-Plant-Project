//dostawca.c - proces dostawcy podzespołu jednego typu, uruchamiany przez Dyrektora.
//dostawca <typ 1..4>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include "blad.h"
#include "common.h"
#include "czas.h"
#include "ipcutil.h"
#include "logger.h"
#include "proces.h"
#include "magazyn.h"

int main(int argc, char *argv[])
{
    blad_ustaw_nazwe("dostawca");
    if(argc != 2){
        blad_uzytkownika("użycie: %s <typ 1..%d>", argv[0], LICZBA_TYPOW);
        return EXIT_FAILURE;
    }
    char *koniec;
    errno = 0;
    long typ = strtol(argv[1], &koniec, 10);
    if(errno != 0 || *koniec != '\0' || typ < 1 || typ > LICZBA_TYPOW){
        blad_uzytkownika("typ podzespołu \"%s\" poza zakresem 1..%d", argv[1], LICZBA_TYPOW);
        return EXIT_FAILURE;
    }

    char rola[32];
    snprintf(rola, sizeof rola, "DOSTAWCA P%ld", typ);
    zasoby_t zasoby;
    proces_inicjuj(rola, KOLOR_DOSTAWCA, &zasoby);
    magazyn_inicjuj(zasoby.pamiec, zasoby.semid);
    const konfiguracja_t *kfg = &zasoby.pamiec->kfg;
    int indeks = (int)typ - 1;

    loguj("START", "typ=P%ld", typ);

    //int numer = 0;
    int dostarczono = 0;
    while(!proces_koniec_pracy){
        if(spij_sym(proces_losuj(kfg->dostawa_min[indeks], kfg->dostawa_max[indeks]), &proces_koniec_pracy) == -1){
            break;
        }
        if(magazyn_dostarcz(indeks, &proces_koniec_pracy) == -1){
            break;
        }
        dostarczono++;
    }

    const char *powod = proces_stop ? "SIGTERM" : proces_koniec_pracy ? "POLECENIE_1" : "MAGAZYN_ZAMKNIETY";
    loguj("KONIEC", "typ=P%ld dostarczono=%d powod=%s", typ, dostarczono, powod);
    pamiec_odlacz(zasoby.pamiec);
    return EXIT_SUCCESS;
}