#ifndef IPCUTIL_H
#define IPCUTIL_H

#include <sys/types.h>
#include <sys/sem.h>
#include "common.h"

//Klucz IPC dla danego identyfikatora
key_t ipc_klucz(char id);

//----- Pamięć dzielona -----

//Tworzy nowy segment, błąd jeśli już istnieje. Zwraca identyfikator shmid
int pamiec_utworz(void);

//Otwiera istniejący segment, zwraca shmid
int pamiec_otworz(void);

//Dołącza segment do przestrzeni adresowej procesu
pamiec_wspolna_t *pamiec_dolacz(int shmid);

//Odłącza segment od procesu
void pamiec_odlacz(pamiec_wspolna_t *pamiec);

//Oznacza segment do usunięcia który znika, gdy ostatni proces się odłączy
void pamiec_usun(int shmid);

//----- Semafory -----

//Tworzy zbiór semaforów, zwraca semid
int sem_utworz(unsigned short wartosci[LICZBA_SEM]);

//Otwiera istniejący zbiór semaforów
int sem_otworz(void);

//Usuwa zbiór semaforów
void sem_usun(int semid);

//Zwraca wartość semafora
int sem_wartosc(int semid, int numer);

//Wykonuje atomowo tablicę operacji, zwraca 0 gdy wykonano wszystkie i -1 gdy przerwano sygnałem
int sem_operacje(int semid, struct sembuf *operacje, int ile);

//P - opuszczenie semafora
int sem_p(int semid, int numer, int ile);

//V - podniesienie semafora
void sem_v(int semid, int numer, int ile);

//Mutex na semaforze - zablokuj/odbloku z SEM_UNDO
void sem_zablokuj(int semid, int numer);
void sem_odblokuj(int semid, int numer);

//Jak sem_operacje, ale czeka najwyżej `sekundy`, zwraca -1 po sygnale albo po upływie limitu czasu
int sem_operacje_limit(int semid, struct sembuf *operacje, int ile, double sekundy);

//----- Kolejka komunikatów -----

//Tworzy kolejkę komunikatów, zwraca msqid
int kolejka_utworz(void);

//Otwiera istniejącą kolejkę komunikatów
int kolejka_otworz(void);

//Dopisuje komunikat na koniec kolejki
void kolejka_wyslij(int msqid, const komunikat_tasmy_t *komunikat);

//Pobiera najstarszy komunikat lub czeka gdy kolejka jest pusta, zwraca 0 gdy sukces a -1 gdy przerwano sygnałem
int kolejka_odbierz(int msqid, komunikat_tasmy_t *komunikat);

//Usuwa kolejkę komunikatów
void kolejka_usun(int msqid);

#endif