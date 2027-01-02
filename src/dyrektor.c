// dyrektor.c - proces nadrzedny symulacji montowni

#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "blad.h"
#include "common.h"
#include "czas.h"
#include "ipcutil.h"
#include "logger.h"
#include "magazyn.h"
#include "parametry.h"
#include "stan.h"
#include "tasma.h"

typedef enum { ROLA_DOSTAWCA, ROLA_PRACOWNIK, ROLA_KIEROWCA } rola_t;
static const char *const PROGRAMY[] = { "dostawca", "pracownik", "kierowca" };

typedef struct {
    pid_t pid; //0 - proces już zebrany przez waitpid()
    rola_t rola;
    int numer;
} potomek_t;

static int shmid = -1;
static int semid = -1;
static int msqid = -1;
static pamiec_wspolna_t *pamiec = NULL;
static volatile sig_atomic_t zakonczenie = 0;
static int zapisz_stan = 0; //ustawiane poleceniem 3

#define MAX_POTOMKOW (LICZBA_TYPOW + LICZBA_STANOWISK + N_MAX)
static potomek_t potomkowie[MAX_POTOMKOW];
static int liczba_potomkow = 0;
static int zywi = 0; //potomkowie, których jeszcze nie zebrano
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

//W potomku przed exec() - handlery odziedziczone po Dyrektorze nie mogą przyjąć sygnału, który przyjdzie, zanim nowy program zainstaluje własne
static void przywroc_sygnaly_potomka(void){
    struct sigaction sa;

    memset(&sa, 0, sizeof sa);
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = SIG_DFL;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGCHLD, &sa, NULL);
    sa.sa_handler = SIG_IGN;
    sigaction(SIGINT, &sa, NULL); //Ctrl+C obsługuje tylko Dyrektor
}

//Uruchamia program potomny przez fork() + exec() i zapamiętuje jego PID
static void uruchom_proces(rola_t rola, int numer){
    char sciezka[PATH_MAX + 64];
    char argument[16];

    snprintf(sciezka, sizeof sciezka, "%s/%s", katalog_programow, PROGRAMY[rola]);
    snprintf(argument, sizeof argument, "%d", numer);
    fflush(stdout); //bufor stdio nie może zostać skopiowany do potomka
    pid_t pid = fork();
    if(pid == -1){
        blad_krytyczny("fork");
    }
    if(pid == 0){
        przywroc_sygnaly_potomka();
        execl(sciezka, PROGRAMY[rola], argument, (char *)NULL);
        perror("execl"); //gdy exec się nie udał
        _exit(EXIT_FAILURE); //_exit - bez opróżniania buforów odziedziczonych
    }
    potomkowie[liczba_potomkow].pid = pid;
    potomkowie[liczba_potomkow].rola = rola;
    potomkowie[liczba_potomkow].numer = numer;
    liczba_potomkow++;
    zywi++;
    loguj("PROCES_URUCHOMIONY", "program=%s arg=%s pid=%d", PROGRAMY[rola], argument, (int)pid);
}

static void uruchom_wszystkich(void){
    for(int typ = 1; typ <= LICZBA_TYPOW; typ++){
        uruchom_proces(ROLA_DOSTAWCA, typ);
    }
    for(int st = 1; st <= LICZBA_STANOWISK; st++){
        uruchom_proces(ROLA_PRACOWNIK, st);
    }
    for(int nr = 1; nr <= pamiec->kfg.N; nr++){
        uruchom_proces(ROLA_KIEROWCA, nr);
    }
}

#define LIMIT_PROB_GOTOWOSCI 50

//definicja poniżej
static void zbierz_zakonczonych(void);

//Czeka aż każdy potomek zainstaluje obsługę sygnałów i zgłosi gotowość semaforem, zwraca 0 gdy wszyscy gotowi lub przerwano Ctrl+C, -1 gdy potomek zakończył się przed gotowością
static int czekaj_na_gotowosc(void){
    int oczekiwani = zywi;
    struct sembuf gotowy = { .sem_num = SEM_GOTOWI, .sem_op = -1, .sem_flg = 0 };

    for(int i = 0; i < oczekiwani; i++){
        int proby = 0;
        while(sem_operacje_limit(semid, &gotowy, 1, 0.2) == -1){
            if(++proby > LIMIT_PROB_GOTOWOSCI){
                blad_uzytkownika("potomkowie nie zgłosili gotowości w ciągu %d s (zgłosiło się %d z %d)", LIMIT_PROB_GOTOWOSCI / 5, i, oczekiwani);
                return -1;
            }
            zbierz_zakonczonych();
            if(zywi < oczekiwani){
                blad_uzytkownika("potomek zakończył się przed zgłoszeniem gotowości (czy programy w katalogu bin/ istnieją?)");
                return -1;
            }
            if(zakonczenie){
                return 0;
            }
        }
    }
    return 0;
}

//Wysyła sygnał wszystkim żywym potomkom danej roli
static void wyslij_sygnal_roli(rola_t rola, int sygnal){
    for(int i = 0; i < liczba_potomkow; i++){
        if(potomkowie[i].pid != 0 && potomkowie[i].rola == rola){
            if(kill(potomkowie[i].pid, sygnal) == -1 && errno != ESRCH){
                blad_krytyczny("kill");
            }
        }
    }
}

//Odnotowuje zakończenie potomka
static void zbierz_potomka(pid_t pid, int status){
    const char *program = "?";
    int numer = 0;

    for(int i = 0; i < liczba_potomkow; i++){
        if(potomkowie[i].pid == pid){
            program = PROGRAMY[potomkowie[i].rola];
            numer = potomkowie[i].numer;
            potomkowie[i].pid = 0;
            break;
        }
    }
    zywi--;
    if(WIFEXITED(status)){
        loguj("PROCES_ZAKONCZONY", "program=%s numer=%d pid=%d kod=%d", program, numer, (int)pid, WEXITSTATUS(status));
    } else if(WIFSIGNALED(status)){
        loguj("PROCES_ZAKONCZONY", "program=%s numer=%d pid=%d sygnal=%d", program, numer, (int)pid, WTERMSIG(status));
    }
}

//Zbiera wszystkich potomków, którzy już się zakończyli
static void zbierz_zakonczonych(void){
    for(;;){
        int status;
        pid_t pid = waitpid(-1, &status, WNOHANG);
        if(pid > 0){
            zbierz_potomka(pid, status);
        } else if(pid == 0 || errno == ECHILD){
            break;
        } else if(errno != EINTR){
            blad_krytyczny("waitpid");
        }
    }
}

//Wysyła SIGTERM wszystkim potomkom i czeka, aż każdy się zakończy
static void zakoncz_potomkow(void){
    for(int i = 0; i < liczba_potomkow; i++){
        if(potomkowie[i].pid != 0 && kill(potomkowie[i].pid, SIGTERM) == -1 && errno != ESRCH){
            blad_krytyczny("kill (SIGTERM)");
        }
    }

    //Po sygnale budzi oczekujących w magazynie, żeby zobaczyli flagę zakończenia
    if(zywi > 0){
        magazyn_obudz_wszystkich();
        tasma_wyslij_znacznik(); //budzi kierowców czekających na pustej taśmie
    }

    while(zywi > 0){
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
        zbierz_potomka(pid, status);
    }
}

//Usuwa wszystkie zasoby IPC
static void sprzatanie(void){
    zakoncz_potomkow(); //Najpierw procesy, potem zasoby
    if(pamiec != NULL){
        pamiec_odlacz(pamiec);
        pamiec = NULL;
    }
    if(msqid != -1){
        kolejka_usun(msqid);
        msqid = -1;
    }
    if(semid != -1){
        sem_usun(semid);
        semid = -1;
    }
    if(shmid != -1){
        pamiec_usun(shmid);
        shmid = -1;
    }
}

static void obsluga_zakonczenia(int sygnal){
    (void)sygnal;
    zakonczenie = 1;
}

static void obsluga_potomka(int sygnal){
    (void)sygnal; //przerywa ppoll() w pętli poleceń
}

static void zainstaluj_handler(int sygnal, void (*handler)(int), int flagi, const char *nazwa){
    struct sigaction sa;

    memset(&sa, 0, sizeof sa);
    sa.sa_handler = handler;
    sa.sa_flags = flagi; //bez SA_RESTART - sygnał przerywa czekanie
    sigemptyset(&sa.sa_mask);
    if(sigaction(sygnal, &sa, NULL) == -1){
        blad_krytyczny(nazwa);
    }
}

static void zainstaluj_sygnaly(void){
    zainstaluj_handler(SIGINT, obsluga_zakonczenia, 0, "sigaction (SIGINT)");
    zainstaluj_handler(SIGTERM, obsluga_zakonczenia, 0, "sigaction (SIGTERM)");
    zainstaluj_handler(SIGCHLD, obsluga_potomka, SA_NOCLDSTOP, "sigaction (SIGCHLD)");

    //Zamknięty potok na wyjściu nie może zabić Dyrektora bez sprzątania, ignorowanie sygnału jest dziedziczone przez exec(), więc dotyczy również potomków
    zainstaluj_handler(SIGPIPE, SIG_IGN, 0, "sigaction (SIGPIPE)");
}

static void utworz_zasoby(const konfiguracja_t *kfg, int mnoznik_x100){
    shmid = pamiec_utworz();
    pamiec = pamiec_dolacz(shmid);
    pamiec->kfg = *kfg;
    pamiec->mnoznik_x100 = mnoznik_x100;
    pamiec->aktywni_pracownicy = LICZBA_STANOWISK;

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

static void pokaz_pomoc(void)
{
    printf("Komendy dyrektora:\n");
    printf(" 1 ------- magazyn kończy pracę (koniec dostaw)\n");
    printf(" 2 ------- montownia kończy pracę (pracownicy kończą montaż)\n");
    printf(" 3 ------- koniec magazynu i montowni, stan magazynu zostanie zapisany\n");
    printf(" 4 ------- ciężarówka na rampie odjeżdża niepełna\n");
    printf(" 5 <1|2> - pracownik wskazanego stanowiska kończy pracę\n");
    printf(" s ------- status      q - zakończenie awaryjne      h - ta pomoc\n");
}

static void pokaz_status(void){
    printf("Parametry: P=%d K=%d M=%d L=%d N=%d, mnożnik czasu %.2fx\n", pamiec->kfg.P, pamiec->kfg.K, pamiec->kfg.M, pamiec->kfg.L, pamiec->kfg.N, pamiec->mnoznik_x100 / (double)MNOZNIK_SKALA);
    printf("Magazyn: P1=%d P2=%d P3=%d P4=%d, zajęte %d/%d%s\n", pamiec->licznik[P1], pamiec->licznik[P2], pamiec->licznik[P3], pamiec->licznik[P4], pamiec->zajete, pamiec->kfg.P, pamiec->magazyn_zamkniety ? " (dostawy zamknięte)" : "");
    printf("Taśma: %d sztuk, masa %d; wyprodukowano S1=%ld S2=%ld, wywieziono %ld\n", pamiec->tasma_sztuk, pamiec->tasma_masa, pamiec->wyprodukowano[S1], pamiec->wyprodukowano[S2], pamiec->wywieziono);
    printf("Procesy potomne: %d żywych, aktywnych pracowników %d, rampa: %s\n", zywi, pamiec->aktywni_pracownicy, pamiec->rampa_pid != 0 ? "zajęta" : "wolna");
}

//Polecenie 1 - magazyn przestaje przyjmować dostawy
static void polecenie_1(void){
    loguj("POLECENIE", "numer=1 magazyn konczy prace (koniec dostaw)");
    wyslij_sygnal_roli(ROLA_DOSTAWCA, SIG_POLECENIE_1); //przerywa sen między dostawami
    magazyn_zamknij_dostawy(); //flaga w pamięci i obudzenie oczekujących
}

//Polecenie 2 - pracownicy kończą montaż
static void polecenie_2(void){
    loguj("POLECENIE", "numer=2 montownia konczy prace");
    wyslij_sygnal_roli(ROLA_PRACOWNIK, SIG_POLECENIE_2);
    magazyn_obudz_wszystkich(); //po sygnale - pracownik czekający na komplet sprawdzi flagę
}

//Polecenie 3 - oba naraz, a po zatrzymaniu wszystkich procesów zapis stanu magazynu
static void polecenie_3(void){
    loguj("POLECENIE", "numer=3 koniec magazynu i montowni, stan zostanie zapisany");
    zapisz_stan = 1;
    wyslij_sygnal_roli(ROLA_DOSTAWCA, SIG_POLECENIE_1);
    wyslij_sygnal_roli(ROLA_PRACOWNIK, SIG_POLECENIE_2);
    magazyn_zamknij_dostawy();
}

//Polecenie 4 - ciężarówka stojąca na rampie odjeżdża z tym co ma
static void polecenie_4(void){
    pid_t pid = pamiec->rampa_pid;

    if(pid == 0){
        loguj("POLECENIE", "numer=4 odrzucone: zadna ciezarowka nie stoi na rampie");
        printf("Żadna ciężarówka nie stoi teraz na rampie.\n");
        return;
    }
    loguj("POLECENIE", "numer=4 odjazd ciezarowki pid=%d", (int)pid);
    if(kill(pid, SIG_POLECENIE_4) == -1 && errno != ESRCH){
        blad_krytyczny("kill (polecenie 4)");
    }
}

//Polecenie 5 - pracownik wskazanego stanowiska kończy pracę po dokończeniu wyrobu
static void polecenie_5(int stanowisko){
    for(int i = 0; i < liczba_potomkow; i++){
        if(potomkowie[i].pid != 0 && potomkowie[i].rola == ROLA_PRACOWNIK && potomkowie[i].numer == stanowisko){
            loguj("POLECENIE", "numer=5 stanowisko=S%d konczy prace", stanowisko);
            if(kill(potomkowie[i].pid, SIG_POLECENIE_5) == -1 && errno != ESRCH){
                blad_krytyczny("kill (polecenie 5)");
            }
            magazyn_obudz_wszystkich();
            return;
        }
    }
    printf("Pracownik stanowiska S%d już zakończył pracę.\n", stanowisko);
}

//Wykonuje jedną komendę, zwraca 1 gdy trzeba zakończyć symulację awaryjnie (q)
static int obsluz_komende(const char *linia){
    int polecenie = 0;
    int argument = 0;
    int pola = sscanf(linia, " %d %d", &polecenie, &argument);

    if(strcmp(linia, "q") == 0){
        zapisz_stan = 0; //przerwanie awaryjne nie zapisuje stanu
        return 1;
    } else if(strcmp(linia, "s") == 0){
        pokaz_status();
    } else if(strcmp(linia, "h") == 0){
        pokaz_pomoc();
    } else if(pola >= 1 && polecenie == 1){
        polecenie_1();
    } else if(pola >= 1 && polecenie == 2){
        polecenie_2();
    } else if(pola >= 1 && polecenie == 3){
        polecenie_3();
    } else if(pola >= 1 && polecenie == 4){
        polecenie_4();
    } else if(pola >= 1 && polecenie == 5){
        if(pola < 2 || argument < 1 || argument > LICZBA_STANOWISK){
            blad_uzytkownika("polecenie 5 wymaga numeru stanowiska 1..%d (np. \"5 1\")", LICZBA_STANOWISK);
        } else {
            polecenie_5(argument);
        }
    } else if(linia[0] != '\0'){
        blad_uzytkownika("nieznana komenda \"%s\" (h = pomoc)", linia);
    }
    return 0;
}

//Pętla poleceń - sygnały SIGINT, SIGTERM i SIGCHLD są blokowane i odblokowywane wewnątrz ppoll(), więc żeden nie zdąży przyjść między sprawdzaniem flag a czekaniem
//pętla kończy się po komendzie `q`, Ctrl+D, Ctrl+C albo gdy wszyscy potomkowie się zakończą
static void petla_polecen(void){
    sigset_t blokowane;
    sigset_t dawna;
    char linia[128];

    sigemptyset(&blokowane);
    sigaddset(&blokowane, SIGINT);
    sigaddset(&blokowane, SIGTERM);
    sigaddset(&blokowane, SIGCHLD);
    if(sigprocmask(SIG_BLOCK, &blokowane, &dawna) == -1){
        blad_krytyczny("sigprocmask");
    }
    setvbuf(stdin, NULL, _IONBF, 0); //jedna linia - jedno zdarzenie dla poll()

    printf("Dyrektor gotowy. Komendy: 1 2 3 4 \"5 <st>\" s q h.\n> ");
    fflush(stdout);
    for(;;){
        zbierz_zakonczonych();
        if(zakonczenie || zywi == 0){
            break;
        }
        struct pollfd wejscie = { .fd = STDIN_FILENO, .events = POLLIN, .revents = 0 };
        if(ppoll(&wejscie, 1, NULL, &dawna) == -1){
            if(errno == EINTR){
                continue;
            }
            blad_krytyczny("ppoll");
        }
        if(!(wejscie.revents & (POLLIN | POLLHUP))){
            continue;
        }
        if(fgets(linia, sizeof linia, stdin) == NULL){
            break; //koniec wejścia (Ctrl+D)
        }
        linia[strcspn(linia, "\n")] = '\0';
        if(obsluz_komende(linia)){
            break;
        }
        printf("> ");
        fflush(stdout);
    }
    if(sigprocmask(SIG_SETMASK, &dawna, NULL) == -1){
        blad_krytyczny("sigprocmask");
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

    if(kfg.czysty){
        stan_usun();
    } else {
        int wczytano = stan_wczytaj(pamiec);
        if(wczytano < 0){
            sprzatanie();
            return EXIT_FAILURE;
        }
        if(wczytano == 1){
            loguj("ODTWORZONO", "P1=%d P2=%d P3=%d P4=%d wolne=%d", pamiec->licznik[P1], pamiec->licznik[P2], pamiec->licznik[P3], pamiec->licznik[P4], pamiec->kfg.P - pamiec->zajete);
        }
    }

    magazyn_inicjuj(pamiec, semid);
    tasma_inicjuj(pamiec, semid, msqid);
    ustal_katalog_programow();
    uruchom_wszystkich();
    if(czekaj_na_gotowosc() == -1){
        sprzatanie();
        return EXIT_FAILURE;
    }

    petla_polecen();

    zakoncz_potomkow();
    if(zapisz_stan){
        stan_zapisz(pamiec);
        loguj("ZAPISANO_STAN", "P1=%d P2=%d P3=%d P4=%d wolne=%d", pamiec->licznik[P1], pamiec->licznik[P2], pamiec->licznik[P3], pamiec->licznik[P4], pamiec->kfg.P - pamiec->zajete);
    }
    loguj("KONIEC", "wyprodukowano_S1=%ld wyprodukowano_S2=%ld wywieziono=%ld na_tasmie=%d", pamiec->wyprodukowano[S1], pamiec->wyprodukowano[S2], pamiec->wywieziono, pamiec->tasma_sztuk);
    printf("Kończenie pracy, usuwanie zasobów IPC...\n");
    sprzatanie();
    return EXIT_SUCCESS;
}