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
static unsigned int ziarno = 1;

static void obsluga_sigterm(int sygnal){
    (void)sygnal;
    proces_stop = 1;
}

static void zainstaluj_sygnaly(void){
    struct sigaction ignoruj;
    struct sigaction zakonczenie;

    //Ctrl+C trafia do całej grupy procesów, zakończeniem zajmuje się Dyrektor
    memset(&ignoruj, 0, sizeof ignoruj);
    ignoruj.sa_handler = SIG_IGN;
    sigemptyset(&ignoruj.sa_mask);
    if(sigaction(SIGINT, &ignoruj, NULL) == -1){
        blad_krytyczny("sigaction (SIGINT)");
    }

    memset(&zakonczenie, 0, sizeof zakonczenie);
    zakonczenie.sa_handler = obsluga_sigterm;
    sigemptyset(&zakonczenie.sa_mask);
    if(sigaction(SIGTERM, &zakonczenie, NULL) == -1){
        blad_krytyczny("sigaction (SIGTERM)");
    }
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
}

double proces_losuj(double min, double max){
    return min + (max - min) * ((double)rand_r(&ziarno) / (double)RAND_MAX);
}