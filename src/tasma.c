//tasma.c - taśma transportowa: kolejka FIFO z dwoma limitami (K, M)
//Limity pilnują dwa semafory zajmowane jedną atomową operacją, a kolejność wyrobów zapewnia kolejka komunikatów. Liczniki w pamięci dzielonej zrobione są pod logi oraz testy

#include "tasma.h"
#include "blad.h"
#include "ipcutil.h"
#include "logger.h"
#include <stdio.h>

static pamiec_wspolna_t *pamiec = NULL;
static int semid = -1;
static int msqid = -1;

void tasma_inicjuj(pamiec_wspolna_t *p, int sem, int msq){
    pamiec = p;
    semid = sem;
    msqid = msq;
}

//Linia logu ze stanem taśmy, wołana pod SEM_TASMA_MUTEX
static void loguj_tasme(const char *zdarzenie, const char *opis){
    loguj(zdarzenie, "%s sztuk_na_tasmie=%d masa_na_tasmie=%d", opis, pamiec->tasma_sztuk, pamiec->tasma_masa);
}

int tasma_poloz(int stanowisko, const volatile sig_atomic_t *stop){
    int masa = MASA_WYROBU[stanowisko];
    struct sembuf rezerwacja[2] = {
        { .sem_num = SEM_TASMA_SZTUKI, .sem_op = -1, .sem_flg = 0 },
        { .sem_num = SEM_TASMA_MASA, .sem_op = -masa, .sem_flg = 0 },
    };
    int czekanie_zalogowane = 0;

    //pierwsza próba bez czekania, potem czeka po sekundzie, żeby sprawdzać *stop
    while(sem_operacje_limit(semid, rezerwacja, 2, czekanie_zalogowane ? 1.0 : 0.0) == -1){
        if(stop != NULL && *stop){
            return -1;
        }
        if(!czekanie_zalogowane){
            loguj("TASMA_PELNA", "stanowisko=S%d masa=%d czeka na miejsce", stanowisko + 1, masa);
            czekanie_zalogowane = 1;
        }
    }

    sem_zablokuj(semid, SEM_TASMA_MUTEX);
    komunikat_tasmy_t wyrob = {
        .mtype = MSG_WYROB, .id = ++pamiec->nastepny_id, .stanowisko = stanowisko, .masa = masa
    };
    kolejka_wyslij(msqid, &wyrob); //numer i msgsnd w jednej sekcji, numer - miejsce w kolejce
    pamiec->tasma_sztuk++;
    pamiec->tasma_masa += masa;
    pamiec->wyprodukowano[stanowisko]++;
    char opis[64];
    snprintf(opis, sizeof opis, "id=%d stanowisko=S%d masa=%d", wyrob.id, stanowisko + 1, masa);
    loguj_tasme("WYROB_NA_TASMIE", opis);
    sem_odblokuj(semid, SEM_TASMA_MUTEX);
    return wyrob.id;
}

int tasma_odbierz(komunikat_tasmy_t *wyrob){
    if(kolejka_odbierz(msqid, wyrob) == -1){
        return -1;
    }
    if (wyrob->mtype == MSG_ZNACZNIK_KONCA){
        return 0;
    }

    sem_zablokuj(semid, SEM_TASMA_MUTEX);
    pamiec->tasma_sztuk--;
    pamiec->tasma_masa -= wyrob->masa;
    pamiec->wywieziono++;
    char opis[64];
    snprintf(opis, sizeof opis, "id=%d stanowisko=S%d masa=%d", wyrob->id, wyrob->stanowisko + 1, wyrob->masa);
    loguj_tasme("WYROB_ZDJETY", opis);
    sem_odblokuj(semid, SEM_TASMA_MUTEX);

    //limity oddaje dopiero po zmniejszeniu liczników, więc liczniki nigdy nie przekroczą K i M
    struct sembuf zwolnienie[2] = {
        { .sem_num = SEM_TASMA_SZTUKI, .sem_op = +1, .sem_flg = 0 },
        { .sem_num = SEM_TASMA_MASA, .sem_op = +wyrob->masa, .sem_flg = 0 },
    };
    sem_operacje(semid, zwolnienie, 2);
    return 0;
}

void tasma_wyslij_znacznik(void){
    komunikat_tasmy_t znacznik = { .mtype = MSG_ZNACZNIK_KONCA, .id = 0, .stanowisko = 0, .masa = 0 };
    kolejka_wyslij(msqid, &znacznik);
}

void tasma_pracownik_konczy(void){
    sem_zablokuj(semid, SEM_TASMA_MUTEX);
    int ostatni = (--pamiec->aktywni_pracownicy == 0);
    if(ostatni){
        tasma_wyslij_znacznik();
        loguj("ZNACZNIK_KONCA", "ostatni pracownik skonczyl, taśma zostanie oprozniona");
    }
    sem_odblokuj(semid, SEM_TASMA_MUTEX);
}