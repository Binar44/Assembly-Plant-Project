// ipcutil.c - tworzenie, dołączanie i usuwanie zasobów IPC

#include "ipcutil.h"
#include "blad.h"
#include <sys/ipc.h>
#include <sys/shm.h>
#include <errno.h>
#include <sys/msg.h>

key_t ipc_klucz(char id){
    key_t klucz = ftok(SCIEZKA_KLUCZA, id);
    if(klucz == -1)
        blad_krytyczny("ftok");
    return klucz;
}

union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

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

//----- Semafory -----

int sem_utworz(unsigned short wartosci[LICZBA_SEM]){
    int semid = semget(ipc_klucz(ID_KLUCZA_SEM), LICZBA_SEM, IPC_CREAT | IPC_EXCL | PRAWA_IPC);
    if(semid == -1){
        blad_krytyczny("semget (utworzenie)");
    }

    union semun arg;
    arg.array = wartosci;
    if(semctl(semid, 0, SETALL, arg) == -1){
        blad_krytyczny("semctl (SETALL)");
    }
    return semid;
}

int sem_otworz(void){
    int semid = semget(ipc_klucz(ID_KLUCZA_SEM), LICZBA_SEM, PRAWA_IPC);
    if(semid == -1){
        blad_krytyczny("semget (otwarcie)");
    }
    return semid;
}

void sem_usun(int semid){
    if(semctl(semid, 0, IPC_RMID) == -1){
        blad_krytyczny("semctl (IPC_RMID)");
    }
}

int sem_wartosc(int semid, int numer){
    int wartosc = semctl(semid, numer, GETVAL);
    if(wartosc == -1){
        blad_krytyczny("semctl (GETVAL)");
    }
    return wartosc;
}

int sem_operacje(int semid, struct sembuf *operacje, int ile){
    if(semop(semid, operacje, (size_t)ile) == -1){
        if(errno == EINTR){
            return -1;
        }
        blad_krytyczny("semop");
    }
    return 0;
}

int sem_p(int semid, int numer, int ile){
    struct sembuf op = {
        .sem_num = numer,
        .sem_op = -ile,
        .sem_flg = 0
    };
    return sem_operacje(semid, &op, 1);
}

void sem_v(int semid, int numer, int ile){
    struct sembuf op = {
        .sem_num = numer,
        .sem_op = ile,
        .sem_flg = 0
    };
    sem_operacje(semid, &op, 1);
    //Bez zwracania wyniku działania sem_operacje(), gdyż V nie może się zablokować
}

void sem_zablokuj(int semid, int numer){
    struct sembuf op = {
        .sem_num = numer,
        .sem_op = -1,
        .sem_flg = SEM_UNDO
    };
    while(sem_operacje(semid, &op, 1) == -1)
        ;
    //Przerwanie sygnałem - czeka dalej
}

void sem_odblokuj(int semid, int numer){
    struct sembuf op = {
        .sem_num = numer,
        .sem_op = +1,
        .sem_flg = SEM_UNDO
    };
    sem_operacje(semid, &op, 1);
}

int sem_operacje_limit(int semid, struct sembuf *operacje, int ile, double sekundy){
    struct timespec limit;
    limit.tv_sec = (time_t)sekundy;
    limit.tv_nsec = (long)((sekundy - (double)(time_t)sekundy) * 1e9);
    if(semtimedop(semid, operacje, (size_t)ile, &limit) == -1){
        if(errno == EINTR || errno == EAGAIN){ //sygnał lub upłynął limit czasu
            return -1;
        }
        blad_krytyczny("semtimedop");
    }
    return 0;
}

// ----- Kolejka komunikatów -----

int kolejka_utworz(void){
    int msqid = msgget(ipc_klucz(ID_KLUCZA_KOLEJKA), IPC_CREAT | IPC_EXCL | PRAWA_IPC);
    if(msqid == -1){
        blad_krytyczny("msgget (utworzenie)");
    }
    return msqid;
}

int kolejka_otworz(void){
    int msqid = msgget(ipc_klucz(ID_KLUCZA_KOLEJKA), PRAWA_IPC);
    if(msqid == -1){
        blad_krytyczny("msgget (otwarcie)");
    }
    return msqid;
}

void kolejka_wyslij(int msqid, const komunikat_tasmy_t *komunikat){
    //IPC_NOWAIT - kolejka jest pilnowana przez semafory, więc nie powinno dojść do zapełnienia. Jeśli by do tego doszło, to oznacza problem z logiką systemu
    if(msgsnd(msqid, komunikat, ROZMIAR_KOMUNIKATU, IPC_NOWAIT) == -1){
        blad_krytyczny("msgsnd");
    }
}

int kolejka_odbierz(int msqid, komunikat_tasmy_t *komunikat){
    //Pierwszym komunikatem w kolejce będzie komunikat o typie 0 bez względu na mtype
    if(msgrcv(msqid, komunikat, ROZMIAR_KOMUNIKATU, 0, 0) == -1){
        if(errno == EINTR){
            return -1;
        }
        blad_krytyczny("msgrcv");
    }
    return 0;
}

void kolejka_usun(int msqid){
    if(msgctl(msqid, IPC_RMID, NULL) == -1){
        blad_krytyczny("msgctl (IPC_RMID)");
    }
}