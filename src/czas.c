//czas.c - czas symulacji i czekanie skalowane mnożnikiem czasu

#include "czas.h"
#include "blad.h"
#include <errno.h>
#include <time.h>

static const pamiec_wspolna_t *pamiec = NULL;

static struct timespec teraz(void){
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC, &t) == -1){
        blad_krytyczny("clock_gettime");
    }
    return t;
}

void czas_inicjuj(const pamiec_wspolna_t *p){
    pamiec = p;
}

double czas_symulacji(void){
    struct timespec t = teraz();
    double rzeczywiste = (double)(t.tv_sec - pamiec->ref_real.tv_sec) + (double)(t.tv_nsec - pamiec->ref_real.tv_nsec) / 1e9;
    return rzeczywiste * pamiec->mnoznik_x100 / (double)MNOZNIK_SKALA;
}

int spij_sym(double sekundy, const volatile sig_atomic_t *stop){
    double rzeczywiste = sekundy * MNOZNIK_SKALA / (double)pamiec->mnoznik_x100;

    //Termin bezwzględny - po przerwaniu sygnałem czeka dalej do tej samej chwili
    struct timespec cel = teraz();
    cel.tv_sec += (time_t)rzeczywiste;
    cel.tv_nsec += (long)((rzeczywiste - (double)(time_t)rzeczywiste) * 1e9);
    if(cel.tv_nsec >= 1000000000L){
        cel.tv_sec++;
        cel.tv_nsec -= 1000000000L;
    }

    for(;;){
        if(stop != NULL && *stop){
            return -1;
        }
        int wynik = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &cel, NULL);
        if(wynik == 0){
            return 0;
        }
        if(wynik != EINTR){
            errno = wynik; //W przypadku funkcji clock_nanosleep kod błędu trzeba ustawić manualnie
            blad_krytyczny("clock_nanosleep");
        }
    }
}