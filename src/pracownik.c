//pracownik.c - proces pracownika stanowiska montażowego uruchamiany przez Dyrektora. Pracownik <stanowisko 1..2>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include "blad.h"
#include "common.h"
#include "czas.h"
#include "ipcutil.h"
#include "logger.h"
#include "magazyn.h"
#include "proces.h"
#include "tasma.h"

int main(int argc, char *argv[]){
    blad_ustaw_nazwe("pracownik");
    if(argc != 2){
        blad_uzytkownika("użycie: %s <stanowisko 1..%d>", argv[0], LICZBA_STANOWISK);
        return EXIT_FAILURE;
    }
    char *koniec;
    errno = 0;
    long numer = strtol(argv[1], &koniec, 10);
    if(errno != 0 || *koniec != '\0' || numer < 1 || numer > LICZBA_STANOWISK){
        blad_uzytkownika("stanowisko \"%s\" poza zakresem 1..%d", argv[1], LICZBA_STANOWISK);
        return EXIT_FAILURE;
    }

    char rola[32];
    snprintf(rola, sizeof rola, "PRACOWNIK S%ld", numer);
    zasoby_t zasoby;
    proces_inicjuj(rola, KOLOR_PRACOWNIK, &zasoby);
    magazyn_inicjuj(zasoby.pamiec, zasoby.semid);
    tasma_inicjuj(zasoby.pamiec, zasoby.semid, zasoby.msqid);
    const konfiguracja_t *kfg = &zasoby.pamiec->kfg;
    int stanowisko = (int)numer - 1;
    loguj("START", "stanowisko=S%ld", numer);

    int wyroby = 0;
    while(!proces_koniec_pracy){
        if(magazyn_pobierz_komplet(stanowisko, &proces_koniec_pracy) == -1){
            break;
        }
        //Montaż nie jest przerywany, stanowisko zawsze kończy składać swój wyrób
        spij_sym(proces_losuj(kfg->montaz_min[stanowisko], kfg->montaz_max[stanowisko]), NULL);
        wyroby++;
        loguj("WYROB_GOTOWY", "stanowisko=S%ld masa=%d nr=%d", numer, MASA_WYROBU[stanowisko], wyroby);
        if(tasma_poloz(stanowisko, &proces_stop) == -1){
            break;
        }
    }

    const char *powod = "BRAK_KOMPLETU";
    if(proces_stop){
        powod = "SIGTERM";
    } else if(proces_koniec_pracy){
        powod = proces_sygnal_konca == SIGUSR2 ? "POLECENIE_2" : "POLECENIE_5";
    }
    loguj("KONIEC", "stanowisko=S%ld wyrobow=%d powod=%s", numer, wyroby, powod);
    tasma_pracownik_konczy();
    pamiec_odlacz(zasoby.pamiec);
    return EXIT_SUCCESS;
}