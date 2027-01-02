//kierowca.c - proces kierowcy ciężarówki, uruchamiany przez Dyrektora
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "blad.h"
#include "common.h"
#include "czas.h"
#include "ipcutil.h"
#include "logger.h"
#include "proces.h"
#include "tasma.h"

//Czeka na rampę (max jedna ciężarówka naraz), zwraca 0 gdy zajęta, -1 gdy przerwano flagą stop
static int zajmij_rampe(int semid){
    struct sembuf op = { .sem_num = SEM_RAMPA, .sem_op = -1, .sem_flg = SEM_UNDO };

    while(!proces_stop){
        if(sem_operacje_limit(semid, &op, 1, 1.0) == 0){
            return 0;
        }
    }
    return -1;
}

static void zwolnij_rampe(int semid){
    struct sembuf op = { .sem_num = SEM_RAMPA, .sem_op = +1, .sem_flg = SEM_UNDO };
    sem_operacje(semid, &op, 1);
}

int main(int argc, char *argv[]){
    blad_ustaw_nazwe("kierowca");
    if(argc != 2){
        blad_uzytkownika("użycie: %s <numer ciężarówki>", argv[0]);
        return EXIT_FAILURE;
    }
    char *koniec_liczby;
    errno = 0;
    long numer = strtol(argv[1], &koniec_liczby, 10);
    if(errno != 0 || *koniec_liczby != '\0' || numer < N_MIN || numer > N_MAX){
        blad_uzytkownika("numer ciężarówki \"%s\" poza zakresem %d..%d", argv[1], N_MIN, N_MAX);
        return EXIT_FAILURE;
    }

    char rola[32];
    snprintf(rola, sizeof rola, "KIEROWCA %ld", numer);
    zasoby_t zasoby;
    proces_inicjuj(rola, KOLOR_KIEROWCA, &zasoby);
    tasma_inicjuj(zasoby.pamiec, zasoby.semid, zasoby.msqid);
    const konfiguracja_t *kfg = &zasoby.pamiec->kfg;
    loguj("START", "kierowca=%ld ladownosc=%d", numer, kfg->L);

    int kursy = 0;
    int koniec = 0;
    while(!koniec && !proces_stop){
        if(zajmij_rampe(zasoby.semid) == -1){
            break;
        }
        proces_odjazd = 0; //polecenie 4 dotyczy tylko ciężarówki stojącej na rampie
        zasoby.pamiec->rampa_pid = getpid();
        loguj("RAMPA_START", "kierowca=%ld", numer);

        int ladunek = 0;
        while(ladunek < kfg->L && !proces_stop && !proces_odjazd){
            komunikat_tasmy_t wyrob;
            if(tasma_odbierz(&wyrob) == -1){ //przerwane sygnałem - sprawdza flagi
                continue;
            }
            if(wyrob.mtype == MSG_ZNACZNIK_KONCA){
                tasma_wyslij_znacznik(); //zostaje dla pozostałych ciężarówek
                koniec = 1;
                break;
            }
            ladunek++;
            loguj("ZALADOWANO", "kierowca=%ld id=%d stanowisko=S%d nr_w_ladunku=%d/%d", numer, wyrob.id, wyrob.stanowisko + 1, ladunek, kfg->L);
        }

        zasoby.pamiec->rampa_pid = 0;
        zwolnij_rampe(zasoby.semid);
        if(proces_stop || (koniec && ladunek == 0)){
            break;
        }

        kursy++;
        loguj("ODJAZD", "kierowca=%ld ladunek=%d/%d powod=%s", numer, ladunek, kfg->L, proces_odjazd ? "POLECENIE_4" : koniec ? "KONIEC" : "PELNA");
        if(spij_sym(proces_losuj(kfg->rejs_min, kfg->rejs_max), &proces_stop) == -1){
            break;
        }
        loguj("POWROT", "kierowca=%ld", numer);
    }

    loguj("KONIEC", "kierowca=%ld kursow=%d", numer, kursy);
    pamiec_odlacz(zasoby.pamiec);
    return EXIT_SUCCESS;
}