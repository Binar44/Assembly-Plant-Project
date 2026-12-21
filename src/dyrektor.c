// dyrektor.c - proces nadrzedny symulacji montowni

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "blad.h"
#include "common.h"
#include "ipcutil.h"
#include "parametry.h"
#include "czas.h"
#include "logger.h"

static int shmid = -1;
static int semid = -1;
static int msqid = -1;
static pamiec_wspolna_t *pamiec = NULL;
static volatile sig_atomic_t zakonczenie = 0;

//Usuwa wszystkie zasoby IPC
static void sprzatanie(void){
    if (pamiec != NULL) {
        pamiec_odlacz(pamiec);
        pamiec = NULL;
    }
    if (msqid != -1) {
        kolejka_usun(msqid);
        msqid = -1;
    }
    if (semid != -1) {
        sem_usun(semid);
        semid = -1;
    }
    if (shmid != -1) {
        pamiec_usun(shmid);
        shmid = -1;
    }
}

static void obsluga_zakonczenia(int sygnal){
    (void)sygnal;
    zakonczenie = 1;
}

static void zainstaluj_sygnaly(void){
    struct sigaction sa;

    memset(&sa, 0, sizeof sa);
    sa.sa_handler = obsluga_zakonczenia;
    sigemptyset(&sa.sa_mask);

    if(sigaction(SIGINT, &sa, NULL) == -1){
        blad_krytyczny("sigaction (SIGINT)");
    }
    if(sigaction(SIGTERM, &sa, NULL) == -1){
        blad_krytyczny("sigaction (SIGTERM)");
    }
}

static void utworz_zasoby(const konfiguracja_t *kfg, int mnoznik_x100){
    shmid = pamiec_utworz();
    pamiec = pamiec_dolacz(shmid);
    pamiec->kfg = *kfg;
    pamiec->mnoznik_x100 = mnoznik_x100;

    if(clock_gettime(CLOCK_MONOTONIC, &pamiec->ref_real) == -1){
        blad_krytyczny("clock_gettime");
    }

    unsigned short wartosci[LICZBA_SEM] = {
        [SEM_MUTEX_STAN] = 1,
        [SEM_TASMA_SZTUKI] = (unsigned short)kfg->K,
        [SEM_TASMA_MASA] = (unsigned short)kfg->M,
        [SEM_TASMA_MUTEX] = 1,
        [SEM_RAMPA] = 1,
        [SEM_LOG] = 1,
    };
    semid = sem_utworz(wartosci);
    msqid = kolejka_utworz();
}

static void pokaz_status(void){
    printf("Parametry: P=%d K=%d M=%d L=%d N=%d, mnożnik czasu %.2fx\n", pamiec->kfg.P, pamiec->kfg.K, pamiec->kfg.M, pamiec->kfg.L, pamiec->kfg.N, pamiec->mnoznik_x100 / (double)MNOZNIK_SKALA);
    printf("Magazyn: P1=%d P2=%d P3=%d P4=%d, zajęte %d/%d\n", pamiec->licznik[P1], pamiec->licznik[P2], pamiec->licznik[P3], pamiec->licznik[P4], pamiec->zajete, pamiec->kfg.P);
    printf("Semafory: taśma wolne sztuki=%d, wolna masa=%d, rampa=%d\n", sem_wartosc(semid, SEM_TASMA_SZTUKI), sem_wartosc(semid, SEM_TASMA_MASA), sem_wartosc(semid, SEM_RAMPA));
}

static void petla_polecen(void){
    char linia[128];

    printf("Dyrektor gotowy. Komendy: s (status), q (wyjście).\n");
    while(!zakonczenie){
        printf("> ");
        fflush(stdout);
        if(fgets(linia, sizeof linia, stdin) == NULL){
            if(errno == EINTR){ //Przerwane sygnałem - sprawdza flagę i kontynuuje
                clearerr(stdin);
                continue;
            }
            break; //Ctrl+D - zamknięcie strumienia wejścia
        }
        linia[strcspn(linia, "\n")] = '\0';
        if(strcmp(linia, "q") == 0){
            break;
        } else if(strcmp(linia, "s") == 0){
            pokaz_status();
        } else if(linia[0] != '\0'){
            blad_uzytkownika("nieznana komenda \"%s\"", linia);
        }
    }
}

int main(int argc, char *argv[])
{
    konfiguracja_t kfg;
    int mnoznik_x100;

    blad_ustaw_nazwe("dyrektor");
    int wynik = parametry_wczytaj(argc, argv, &kfg, &mnoznik_x100);
    if(wynik != 0){
        if(wynik < 0){
            return EXIT_FAILURE;
        } else {
            return EXIT_SUCCESS;
        }
    }

    blad_ustaw_sprzatanie(sprzatanie);
    zainstaluj_sygnaly();
    utworz_zasoby(&kfg, mnoznik_x100);
    printf("Zasoby IPC utworzone (pamięć %d, semafory %d, kolejka %d).", shmid, semid, msqid);

    czas_inicjuj(pamiec);
    logger_ustaw_role("DYREKTOR", KOLOR_DYREKTOR);
    logger_otworz(semid, 1);
    loguj("START", "P=%d K=%d M=%d L=%d N=%d mnoznik=%.2f", kfg.P, kfg.K, kfg.M, kfg.L, kfg.N, mnoznik_x100 / (double)MNOZNIK_SKALA);

    petla_polecen();

    loguj("KONIEC", "praca zakonczona normalnie");

    printf("Kończenie pracy, usuwanie zasobów IPC.\n");
    sprzatanie();
    return EXIT_SUCCESS;
}