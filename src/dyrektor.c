// dyrektor.c - proces nadrzedny symulacji montowni

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <limits.h>
#include <sys/wait.h>
#include <unistd.h>
#include "blad.h"
#include "common.h"
#include "ipcutil.h"
#include "parametry.h"
#include "czas.h"
#include "logger.h"
#include "magazyn.h"
#include "tasma.h"

static int shmid = -1;
static int semid = -1;
static int msqid = -1;
static pamiec_wspolna_t *pamiec = NULL;
static volatile sig_atomic_t zakonczenie = 0;

#define MAX_POTOMKOW (LICZBA_TYPOW + LICZBA_STANOWISK + N_MAX)
static pid_t potomkowie[MAX_POTOMKOW];
static int liczba_potomkow = 0;
static char katalog_programow[PATH_MAX];

//Wszystkie programy leżą w tym samym katalogu co Dyrektor
static void ustal_katalog_programow(void){
    ssize_t dlugosc = readlink("/proc/self/exe", katalog_programow, sizeof katalog_programow - 1);
    if(dlugosc == -1){
        blad_krytyczny("readlink (/proc/self/exe)");
    }
    katalog_programow[dlugosc] = '\0';
    char *ukosnik = strrchr(katalog_programow, '/');
    if(ukosnik != NULL){
        *ukosnik = '\0';
    }
}

//Uruchamia program potomny przez fork() + exec() i zapamiętuje jego PID
static void uruchom_proces(const char *program, const char *argument){
    char sciezka[PATH_MAX + 64];

    snprintf(sciezka, sizeof sciezka, "%s/%s", katalog_programow, program);
    fflush(stdout); //bufor stdio nie może zostać skopiowany do potomka
    pid_t pid = fork();
    if(pid == -1){
        blad_krytyczny("fork");
    }
    if(pid == 0){
        execl(sciezka, program, argument, (char *)NULL);
        perror("execl"); //tu program dochodzi tylko wtedy, gdy exec się nie uda
        _exit(EXIT_FAILURE); //_exit - bez opróżniania buforów odziedziczonych po rodzicu
    }
    potomkowie[liczba_potomkow++] = pid;
    loguj("PROCES_URUCHOMIONY", "program=%s arg=%s pid=%d", program, argument, (int)pid);
}

static void uruchom_dostawcow(void){
    for(int typ = 1; typ <= LICZBA_TYPOW; typ++){
        char argument[8];
        snprintf(argument, sizeof argument, "%d", typ);
        uruchom_proces("dostawca", argument);
    }
}

static void uruchom_pracownikow(void){
    for(int st = 1; st <= LICZBA_STANOWISK; st++){
        char argument[8];
        snprintf(argument, sizeof argument, "%d", st);
        uruchom_proces("pracownik", argument);
    }
}

static void uruchom_kierowcow(void){
    for(int nr = 1; nr <= pamiec->kfg.N; nr++){
        char argument[16];
        snprintf(argument, sizeof argument, "%d", nr);
        uruchom_proces("kierowca", argument);
    }
}

//Wysyła SIGTERM wszystkim potomkom i czeka, aż każdy się zakończy
static void zakoncz_potomkow(void){
    for(int i = 0; i < liczba_potomkow; i++){
        if(kill(potomkowie[i], SIGTERM) == -1 && errno != ESRCH){
            blad_krytyczny("kill (SIGTERM)");
        }
    }

    //Po sygnale budzi oczekujących w magazynie, żeby zobaczyli flagę zakończenia
    if(liczba_potomkow > 0){
        magazyn_obudz_wszystkich();
        tasma_wyslij_znacznik(); //budzi kierowców czekających na pustej taśmie
    }

    int pozostalo = liczba_potomkow;
    while(pozostalo > 0){
        int status;
        pid_t pid = waitpid(-1, &status, 0);
        if(pid == -1){
            if(errno == EINTR){
                continue;
            }
            if(errno == ECHILD){
                break;
            }
            blad_krytyczny("waitpid");
        }
        pozostalo--;
        if(WIFEXITED(status)){
            loguj("PROCES_ZAKONCZONY", "pid=%d kod=%d", (int)pid, WEXITSTATUS(status));
        } else if(WIFSIGNALED(status)){
            loguj("PROCES_ZAKONCZONY", "pid=%d sygnal=%d", (int)pid, WTERMSIG(status));
        }
    }
    liczba_potomkow = 0;
}

//Usuwa wszystkie zasoby IPC
static void sprzatanie(void){
    zakoncz_potomkow(); //Najpierw procesy, potem zasoby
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

    //Zamknięty potok na wyjściu nie może zabić Dyrektora bez sprzątania, ignorowanie sygnału jest dziedziczone przez exec(), więc dotyczy również potomków
    struct sigaction ignoruj;
    memset(&ignoruj, 0, sizeof ignoruj);
    ignoruj.sa_handler = SIG_IGN;
    sigemptyset(&ignoruj.sa_mask);
    if(sigaction(SIGPIPE, &ignoruj, NULL) == -1){
        blad_krytyczny("sigaction (SIGPIPE)");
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
    printf("Zasoby IPC utworzone (pamięć %d, semafory %d, kolejka %d).\n", shmid, semid, msqid);

    czas_inicjuj(pamiec);
    logger_ustaw_role("DYREKTOR", KOLOR_DYREKTOR);
    logger_otworz(semid, 1);
    loguj("START", "P=%d K=%d M=%d L=%d N=%d mnoznik=%.2f", kfg.P, kfg.K, kfg.M, kfg.L, kfg.N, mnoznik_x100 / (double)MNOZNIK_SKALA);

    magazyn_inicjuj(pamiec, semid);
    tasma_inicjuj(pamiec, semid, msqid);
    ustal_katalog_programow();
    uruchom_dostawcow();
    uruchom_pracownikow();
    uruchom_kierowcow();

    petla_polecen();

    zakoncz_potomkow();
    loguj("KONIEC", "praca zakonczona normalnie");

    printf("Kończenie pracy, usuwanie zasobów IPC.\n");
    sprzatanie();
    return EXIT_SUCCESS;
}