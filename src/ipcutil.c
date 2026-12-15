// ipcutil.c - tworzenie, dołączanie i usuwanie zasobów IPC

#include "ipcutil.h"
#include "blad.h"
#include <sys/ipc.h>
#include <sys/shm.h>

key_t ipc_klucz(char id){
    key_t klucz = ftok(SCIEZKA_KLUCZA, id);
    if(klucz == -1)
        blad_krytyczny("ftok");
    return klucz;
}

// ----- Pamięć dzielona -----

int pamiec_utworz(void){
    int shmid = shmget(ipc_klucz(ID_KLUCZA_PAMIEC), sizeof(pamiec_wspolna_t), IPC_CREAT | IPC_EXCL | PRAWA_IPC);
    if(shmid == -1){
        blad_krytyczny("shmget (utworzenie)");
    }
    return shmid;
}

int pamiec_otworz(void){
    int shmid = shmget(ipc_klucz(ID_KLUCZA_PAMIEC), sizeof(pamiec_wspolna_t), PRAWA_IPC);
    if(shmid == -1){
        blad_krytyczny("shmget (otwarcie)");
    }
    return shmid;
}

pamiec_wspolna_t *pamiec_dolacz(int shmid){
    void *adres = shmat(shmid, NULL, 0);
    if(adres == (void *)-1){
        blad_krytyczny("shmat");
    }
    return adres;
}

void pamiec_odlacz(pamiec_wspolna_t *pamiec){
    if(shmdt(pamiec) == -1){
        blad_krytyczny("shmdt");
    }
}

void pamiec_usun(int shmid){
    if(shmctl(shmid, IPC_RMID, NULL) == -1){
        blad_krytyczny("shmctl (IPC_RMID)");
    }
}