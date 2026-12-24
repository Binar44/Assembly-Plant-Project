//magazyn.c - magazyn podzespołów jako monitor na semaforach

/* Stan magazynu leży w pamięci dzielonej i jest chroniony mutexem SEM_MUTEX_STAN.
 * Proces, który nie może wykonać operacji, zapisuje się jako oczekujący i śpi na własnym semaforze.
 * Każda zmiana stanu budzi wszystkich oczekujących, a ci sprawdzają warunek od nowa */

#include "magazyn.h"
#include "ipcutil.h"
#include "logger.h"

#include <stdio.h>

static pamiec_wspolna_t *pamiec = NULL;
static int semid = -1;

void magazyn_inicjuj(pamiec_wspolna_t *p, int sem){
    pamiec = p;
    semid = sem;
}

//Budzi oczekujących, wywołujący trzyma SEM_MUTEX_STAN
static void obudz_wszystkich(void){
    for(int i = 0; i < LICZBA_OCZEKUJACYCH; i++){
        if(pamiec->czeka[i]){
            pamiec->czeka[i] = 0;
            sem_v(semid, SEM_CZEKA_BAZA + i, 1);
        }
    }
}

//Zwalnia mutex, śpi na własnym semaforze i bierze mutex z powrotem, wywołujący trzyma SEM_MUTEX_STAN przed i po wywołaniu
static void czekaj(int numer){
    pamiec->czeka[numer] = 1;
    sem_odblokuj(semid, SEM_MUTEX_STAN);
    sem_p(semid, SEM_CZEKA_BAZA + numer, 1); //-1 po sygnale - i tak sprawdza warunek od nowa
    sem_zablokuj(semid, SEM_MUTEX_STAN);
    pamiec->czeka[numer] = 0;
}

//Reguła rezerwy - po dostawie musi zostać miejsce na jedną sztukę każdego z brakujących typów materiałów
static int mozna_dostarczyc(int typ){
    int wolne = pamiec->kfg.P - pamiec->zajete;
    int rezerwa = 0;

    if(!pamiec->kfg.bez_rezerwy){
        for(int j = 0; j < LICZBA_TYPOW; j++){
            if(j != typ && pamiec->licznik[j] == 0){
                rezerwa += ROZMIAR_PODZESPOLU[j];
            }
        }
    }
    return wolne - ROZMIAR_PODZESPOLU[typ] >= rezerwa;
}

static int jest_komplet(int stanowisko){
    for(int j = 0; j < LICZBA_TYPOW; j++){
        if(pamiec->licznik[j] < KOMPLET[stanowisko][j]){
            return 0;
        }
    }
    return 1;
}

//Linia logu ze stanem magazynu - wołana pod mutexem, więc stan zgadza się z faktyczną wartością ze zdarzenia
static void loguj_stan(const char *zdarzenie, const char *opis){
    loguj(zdarzenie, "%s P1=%d P2=%d P3=%d P4=%d wolne=%d", opis, pamiec->licznik[P1], pamiec->licznik[P2], pamiec->licznik[P3], pamiec->licznik[P4], pamiec->kfg.P - pamiec->zajete);
}

int magazyn_dostarcz(int typ, const volatile sig_atomic_t *stop){
    char opis[32];
    int wynik = 0;
    int czekanie_zalogowane = 0;

    snprintf(opis, sizeof opis, "typ=P%d", typ + 1);
    sem_zablokuj(semid, SEM_MUTEX_STAN);
    for(;;){
        if(pamiec->magazyn_zamkniety || (stop != NULL && *stop)){
            wynik = -1;
            break;
        }
        if(mozna_dostarczyc(typ)){
            pamiec->licznik[typ]++;
            pamiec->zajete += ROZMIAR_PODZESPOLU[typ];
            loguj_stan("DOSTAWA_OK", opis);
            obudz_wszystkich();
            break;
        }
        if(!czekanie_zalogowane){
            loguj_stan("DOSTAWA_CZEKA", opis);
            czekanie_zalogowane = 1;
        }
        czekaj(OCZEKUJACY_DOSTAWCA(typ));
    }
    sem_odblokuj(semid, SEM_MUTEX_STAN);
    return wynik;
}

int magazyn_pobierz_komplet(int stanowisko, const volatile sig_atomic_t *stop)
{
    char opis[32];
    int wynik = 0;
    int czekanie_zalogowane = 0;

    snprintf(opis, sizeof opis, "stanowisko=S%d", stanowisko + 1);
    sem_zablokuj(semid, SEM_MUTEX_STAN);
    for(;;){
        if(stop != NULL && *stop){
            wynik = -1;
            break;
        }
        if(jest_komplet(stanowisko)){
            for(int j = 0; j < LICZBA_TYPOW; j++){
                pamiec->licznik[j] -= KOMPLET[stanowisko][j];
                pamiec->zajete -= KOMPLET[stanowisko][j] * ROZMIAR_PODZESPOLU[j];
            }
            loguj_stan("KOMPLET_POBRANY", opis);
            obudz_wszystkich();
            break;
        }
        if(pamiec->magazyn_zamkniety){ //Po komplecie zapas jest nadal wydawany
            loguj_stan("BRAK_KOMPLETU", opis);
            wynik = -1;
            break;
        }
        if(!czekanie_zalogowane){
            loguj_stan("KOMPLET_CZEKA", opis);
            czekanie_zalogowane = 1;
        }
        czekaj(OCZEKUJACY_STANOWISKO(stanowisko));
    }
    sem_odblokuj(semid, SEM_MUTEX_STAN);
    return wynik;
}

void magazyn_zamknij_dostawy(void){
    sem_zablokuj(semid, SEM_MUTEX_STAN);
    pamiec->magazyn_zamkniety = 1;
    loguj_stan("MAGAZYN_ZAMKNIETY", "dostawy=zamkniete");
    obudz_wszystkich();
    sem_odblokuj(semid, SEM_MUTEX_STAN);
}

void magazyn_obudz_wszystkich(void){
    sem_zablokuj(semid, SEM_MUTEX_STAN);
    obudz_wszystkich();
    sem_odblokuj(semid, SEM_MUTEX_STAN);
}