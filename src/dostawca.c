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
    loguj("START", "typ=P%ld", typ);

    int numer = 0;
    while(!proces_stop){
        if(spij_sym(1.0, &proces_stop) == -1){
            break;
        }
        numer++;
        loguj("TIK", "typ=P%ld nr=%d", typ, numer);
    }

    loguj("KONIEC", "typ=P%ld tikow=%d", typ, numer);
    pamiec_odlacz(zasoby.pamiec);
    return EXIT_SUCCESS;
}