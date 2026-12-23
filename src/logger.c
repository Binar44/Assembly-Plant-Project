//logger.c - logi symulacji

#include "logger.h"
#include "blad.h"
#include "common.h"
#include "czas.h"
#include "ipcutil.h"
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define ROZMIAR_LINII 512
#define KATALOG_LOGU "logs"

static int fd_logu = -1;
static int semid_logu = -1;
static char rola_procesu[32] = "PROCES";
static const char *kolor_procesu = "";

void logger_ustaw_role(const char *rola, const char *kolor)
{
    snprintf(rola_procesu, sizeof rola_procesu, "%s", rola);
    kolor_procesu = kolor;
}

void logger_otworz(int semid, int obetnij)
{
    semid_logu = semid;
    if(mkdir(KATALOG_LOGU, 0755) == -1 && errno != EEXIST){
        blad_krytyczny("mkdir (logs)");
    }
    int flagi = O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC | (obetnij ? O_TRUNC : 0);
    fd_logu = open(SCIEZKA_LOGU, flagi, 0644);
    if(fd_logu == -1){
        blad_krytyczny("open (plik logu)");
    }
}

void loguj(const char *zdarzenie, const char *format, ...)
{
    char pola[ROZMIAR_LINII];
    char linia[ROZMIAR_LINII + 128];

    va_list argumenty;
    va_start(argumenty, format);
    vsnprintf(pola, sizeof pola, format, argumenty);
    va_end(argumenty);

    struct timespec rzeczywisty;
    clock_gettime(CLOCK_REALTIME, &rzeczywisty);
    struct tm czas_lokalny;
    localtime_r(&rzeczywisty.tv_sec, &czas_lokalny);
    char data[32];
    strftime(data, sizeof data, "%Y-%m-%d %H:%M:%S", &czas_lokalny);

    int dlugosc = snprintf(linia, sizeof linia, "%s.%03ld [T+%.1fs] [%s pid=%d] %s %s\n", data, rzeczywisty.tv_nsec / 1000000, czas_symulacji(), rola_procesu, (int)getpid(), zdarzenie, pola);
    if(dlugosc < 0){
        return;
    }
    if((size_t)dlugosc >= sizeof linia){ //Zachowanie znaku nowej linii
        dlugosc = (int)sizeof linia - 1;
        linia[dlugosc - 1] = '\n';
    }

    ssize_t zapisano = 0;
    sem_zablokuj(semid_logu, SEM_LOG);
    if(fd_logu != -1){
        zapisano = write(fd_logu, linia, (size_t)dlugosc);
    }
    if(isatty(STDOUT_FILENO)){ //Kolory tylko w terminalu, nie w potoku
        char terminal[ROZMIAR_LINII + 160];
        int n = snprintf(terminal, sizeof terminal, "%s%.*s%s\n", kolor_procesu, dlugosc - 1, linia, KOLOR_RESET);
        if(n > 0){
            ssize_t ignoruj = write(STDOUT_FILENO, terminal, (size_t)n);
            (void)ignoruj;
        }
    } else {
        ssize_t ignoruj = write(STDOUT_FILENO, linia, (size_t)dlugosc);
        (void)ignoruj;
    }
    sem_odblokuj(semid_logu, SEM_LOG);

    if(zapisano == -1){
        blad_krytyczny("write (plik logu)");
    }
}