//proces.c - wspólny start procesów potomnych

#include "proces.h"
#include "blad.h"
#include "czas.h"
#include "ipcutil.h"
#include "logger.h"
#include <signal.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

volatile sig_atomic_t proces_stop = 0;
volatile sig_atomic_t proces_koniec_pracy = 0;
volatile sig_atomic_t proces_sygnal_konca = 0;
volatile sig_atomic_t proces_odjazd = 0;

static unsigned int ziarno = 1;

static void obsluga_sigterm(int sygnal){
    proces_stop = 1;
    proces_sygnal_konca = sygnal;
    proces_koniec_pracy = 1;
}

static void obsluga_konca_pracy(int sygnal){
    proces_sygnal_konca = sygnal; //najpierw numer sygnału, potem flaga
    proces_koniec_pracy = 1;
}

static void obsluga_odjazdu(int sygnal){
    (void)sygnal;
    proces_odjazd = 1;
}

//Instaluje handler bez SA_RESTART - sygnał przerywa czekanie na semaforze i w kolejce
static void zainstaluj_handler(int sygnal, void (*handler)(int), const char *nazwa){
    struct sigaction sa;

    memset(&sa, 0, sizeof sa);
    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    if(sigaction(sygnal, &sa, NULL) == -1){
        blad_krytyczny(nazwa);
    }
}

static void zainstaluj_sygnaly(void){
    //Ctrl+C trafia do całej grupy procesów, zakończeniem zajmuje się Dyrektor
    zainstaluj_handler(SIGINT, SIG_IGN, "sigaction (SIGINT)");
    zainstaluj_handler(SIGTERM, obsluga_sigterm, "sigaction (SIGTERM)");
    zainstaluj_handler(SIG_POLECENIE_1, obsluga_konca_pracy, "sigaction (polecenie 1)");
    zainstaluj_handler(SIG_POLECENIE_2, obsluga_konca_pracy, "sigaction (polecenie 2)");
    zainstaluj_handler(SIG_POLECENIE_5, obsluga_konca_pracy, "sigaction (polecenie 5)");
    zainstaluj_handler(SIG_POLECENIE_4, obsluga_odjazdu, "sigaction (polecenie 4)");
}

void proces_inicjuj(const char *rola, const char *kolor, zasoby_t *zasoby){
    blad_ustaw_nazwe(rola);
    zainstaluj_sygnaly();

    zasoby->pamiec = pamiec_dolacz(pamiec_otworz());
    zasoby->semid = sem_otworz();
    zasoby->msqid = kolejka_otworz();

    ziarno = (unsigned int)getpid() * 2654435761u ^ (unsigned int)time(NULL);
    czas_inicjuj(zasoby->pamiec);
    logger_ustaw_role(rola, kolor);
    logger_otworz(zasoby->semid, 0);
    //od tej chwili procesom można bezpiecznie wysyłać sygnały
    sem_v(zasoby->semid, SEM_GOTOWI, 1);
}

double proces_losuj(double min, double max){
    return min + (max - min) * ((double)rand_r(&ziarno) / (double)RAND_MAX);
}