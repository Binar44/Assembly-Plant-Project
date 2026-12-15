#ifndef IPCUTIL_H
#define IPCUTIL_H

#include <sys/types.h>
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

#endif