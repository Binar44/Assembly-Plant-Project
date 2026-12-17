/* common.h - plik wspólny dla wszystkich skryptów zawierający definicje dla projektu */

#ifndef COMMON_H //pragma_once
#define COMMON_H

#include <signal.h>
#include <sys/types.h>
#include <time.h>

// ----- Podzespoły i wyroby -----

#define LICZBA_TYPOW 4
enum { P1 = 0, P2 = 1, P3 = 2, P4 = 3 };

//ilość zajmowanego miejsca dla każdego z podzespołów
#define ROZMIAR_P1 1
#define ROZMIAR_P2 2
#define ROZMIAR_P3 3
#define ROZMIAR_P4 3

#define LICZBA_STANOWISK 2
enum { S1 = 0, S2 = 1 };

#define MASA_S1 (ROZMIAR_P1 + ROZMIAR_P2 + ROZMIAR_P3)
#define MASA_S2 (ROZMIAR_P2 + ROZMIAR_P3 + ROZMIAR_P4)

static const int ROZMIAR_PODZESPOLU[LICZBA_TYPOW] = { ROZMIAR_P1, ROZMIAR_P2, ROZMIAR_P3, ROZMIAR_P4 };

static const int MASA_WYROBU[LICZBA_STANOWISK] = { MASA_S1, MASA_S2 };

//ile sztuk danego typu zużywa jeden wyrób w każdym ze stanowisk
static const int KOMPLET[LICZBA_STANOWISK][LICZBA_TYPOW] = {
    { 1, 1, 1, 0 }, //S1 = P1 + P2 + P3
    { 0, 1, 1, 1 }, //S2 = P2 + P3 + P4
};

// ----- Limity i wartości domyślne -----

#define P_MIN (ROZMIAR_P1 + ROZMIAR_P2 + ROZMIAR_P3 + ROZMIAR_P4) //9
#define P_MAX 10000
#define K_MIN 2 //dla K=1 nie da się spełnić 8 <= M < 8K
#define K_MAX 1000
#define M_MIN MASA_S2
#define M_MAX 32767 //maksymalna wartość semafora SysV
#define L_MIN 1
#define L_MAX 1000
#define N_MIN 1
#define N_MAX 10

#define MNOZNIK_SKALA 100 //mnożnik czasu trzymany jako liczba całkowita w setnych
#define MNOZNIK_MIN 10 //0,1x
#define MNOZNIK_MAX 10000 //100x

#define P_DOMYSLNE 40
#define K_DOMYSLNE 10
#define M_DOMYSLNE 70
#define L_DOMYSLNE 6
#define N_DOMYSLNE 3

//Czasy domyślne
#define DOSTAWA_MIN_DOMYSLNE 0.2
#define DOSTAWA_MAX_DOMYSLNE 0.6
#define MONTAZ_MIN_DOMYSLNE 0.8
#define MONTAZ_MAX_DOMYSLNE 1.6
#define REJS_MIN_DOMYSLNE 2.0
#define REJS_MAX_DOMYSLNE 5.0
#define MNOZNIK_DOMYSLNY MNOZNIK_SKALA //1.0x

// ----- Konfiguracja (czasy w sekundach, czas bazowy przed skalowaniem) -----

typedef struct {
    int P, K, M, L, N;
    double dostawa_min[LICZBA_TYPOW], dostawa_max[LICZBA_TYPOW];
    double montaz_min[LICZBA_STANOWISK], montaz_max[LICZBA_STANOWISK];
    double rejs_min, rejs_max;
} konfiguracja_t;

// ----- Semafory -----

//oczekujący na magazyn (monitor): 4 dostawców i 2 stanowiska
#define LICZBA_OCZEKUJACYCH 6
#define OCZEKUJACY_DOSTAWCA(typ) (typ)
#define OCZEKUJACY_STANOWISKO(st) (LICZBA_TYPOW + (st))

enum {
    SEM_MUTEX_STAN = 0, //mutex: liczniki magazynu, flagi, zegar symulacji
    SEM_CZEKA_BAZA = 1, //1..6: semafory oczekujących (SEM_CZEKA_BAZA + nr)
    SEM_TASMA_SZTUKI = 7, //wartość początkowa K: wolne miejsca na taśmie
    SEM_TASMA_MASA = 8, //wartość początkowa M: wolny udźwig taśmy
    SEM_TASMA_MUTEX = 9, //nadawanie numeru wyrobu i msgsnd() w jednej sekcji
    SEM_RAMPA = 10, //wartość początkowa 1: jedna ciężarówka na rampie
    SEM_LOG = 11, //mutex pliku logu i terminala
    LICZBA_SEM = 12
};

// ----- Pamięć dzielona -----

//Flagi oznaczone volatile są czytane w pętlach bez blokowania mutexa
//bez volatile kompilator mógłby trzymać wartość w rejestrze i nigdy nie zobaczyłby zmiany zrobionej przez inny proces. Program zapisuje je pod SEM_MUTEX_STAN

typedef struct {
    konfiguracja_t kfg; //ustawiona raz przez Dyrektora, potem tylko odczyt

    // --- magazyn (chronione SEM_MUTEX_STAN) ---
    int licznik[LICZBA_TYPOW]; //ile sztuk każdego typu
    int zajete; //zajęte jednostki = suma licznik[i] * rozmiar[i]
    int czeka[LICZBA_OCZEKUJACYCH]; //1 = proces zapisał się jako oczekujący

    // --- flagi sterujące (polecenia dyrektora) ---
    volatile int magazyn_zamkniety; //polecenie 1 i 3: koniec dostaw
    volatile int montownia_zamknieta; //polecenie 2 i 3: koniec montażu
    volatile int stanowisko_wylaczone[LICZBA_STANOWISK]; //polecenie 5
    int aktywni_pracownicy; //ilu pracowników jeszcze pracuje

    // --- taśma (chronione SEM_TASMA_MUTEX) ---
    int tasma_sztuk; //ile wyrobów leży na taśmie
    int tasma_masa; //łączna masa wszystkich produktów na taśmie
    int nastepny_id; //numer kolejnego wyrobu

    // --- rampa ---
    volatile pid_t rampa_pid; //PID ciężarówki na rampie, 0 = rampa pusta

    // --- statystyki ---
    long wyprodukowano[LICZBA_STANOWISK]; //ile wyprodukowona
    long wywieziono; //ile wywieziono

    // --- zegar symulacji ---
    int mnoznik_x100; //mnożnik czasu * MNOZNIK_SKALA
    struct timespec ref_real; //chwila ostatniej zmiany mnożnika
    double ref_sym; //czas symulacji w tej chwili (w sekundach)
} pamiec_wspolna_t;

// ----- Taśma - kolejka komunikatów -----

#define MSG_WYROB 1 //mtype komunikatu z wyrobem
#define MSG_ZNACZNIK_KONCA 2 //mtype znacznika końca produkcji

typedef struct {
    long mtype; //wymagane przez msgsnd(): pierwsze pole, > 0
    int  id; //numer wyrobu nadany przy kładzeniu na taśmę
    int  stanowisko; //S1 lub S2
    int  masa;
} komunikat_tasmy_t;

#define ROZMIAR_KOMUNIKATU (sizeof(komunikat_tasmy_t) - sizeof(long))

// ----- Klucze i prawa dostępu IPC -----

#define SCIEZKA_KLUCZA "." //katalog roboczy Dyrektora
#define ID_KLUCZA_PAMIEC 'm'
#define ID_KLUCZA_SEM 's'
#define ID_KLUCZA_KOLEJKA 'q'
#define PRAWA_IPC 0600 //minimalne prawa

// ----- Sygnały poleceń -----

#define SIG_POLECENIE_1 SIGUSR1 //koniec pracy magazynu
#define SIG_POLECENIE_2 SIGUSR2 //koniec pracy montowni
#define SIG_POLECENIE_3 SIGTERM //koniec pracy magazynu i montowni + zapis stanu do pliku binarnego
#define SIG_POLECENIE_4 SIGRTMIN //natychmiastowy odjazd ciężarówki
#define SIG_POLECENIE_5 (SIGRTMIN + 1) //koniec pracy wskazanego stanowiska
#define SIG_MNOZNIK (SIGRTMIN + 2) //zmiana mnożnika czasu

// ----- Pliki -----

#define SCIEZKA_LOGU "logs/montownia.log"
#define SCIEZKA_STANU "magazyn.state"

#endif