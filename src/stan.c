//stan.c - zapis i odczyt stanu magazynu (polecenie 3 / ponowne uruchomienie)

#include "stan.h"
#include "blad.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

#define SCIEZKA_TYMCZASOWA SCIEZKA_STANU ".tmp"

void stan_zapisz(const pamiec_wspolna_t *pamiec){
    char tresc[256];
    int dlugosc = snprintf(tresc, sizeof tresc, "P=%d\nP1=%d\nP2=%d\nP3=%d\nP4=%d\n", pamiec->kfg.P, pamiec->licznik[P1], pamiec->licznik[P2], pamiec->licznik[P3], pamiec->licznik[P4]);

    //zapis do pliku tymczasowego i podmienienie go rename() - plik stanu musi być kompletny
    int fd = open(SCIEZKA_TYMCZASOWA, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if(fd == -1){
        blad_krytyczny("open (plik stanu)");
    }
    if(write(fd, tresc, (size_t)dlugosc) != dlugosc){
        blad_krytyczny("write (plik stanu)");
    }
    if(close(fd) == -1){
        blad_krytyczny("close (plik stanu)");
    }
    if(rename(SCIEZKA_TYMCZASOWA, SCIEZKA_STANU) == -1){
        blad_krytyczny("rename (plik stanu)");
    }
}

int stan_wczytaj(pamiec_wspolna_t *pamiec){
    int fd = open(SCIEZKA_STANU, O_RDONLY);
    if(fd == -1){
        if(errno == ENOENT){
            return 0;
        }
        blad_krytyczny("open (plik stanu)");
    }
    char tresc[256];
    ssize_t przeczytano = read(fd, tresc, sizeof tresc - 1);
    if(przeczytano == -1){
        blad_krytyczny("read (plik stanu)");
    }
    close(fd);
    tresc[przeczytano] = '\0';

    int zapisane_p;
    int licznik[LICZBA_TYPOW];
    if(sscanf(tresc, "P=%d P1=%d P2=%d P3=%d P4=%d", &zapisane_p, &licznik[P1], &licznik[P2], &licznik[P3], &licznik[P4]) != 5){
        blad_uzytkownika("plik %s ma niepoprawny format (opcja -C pomija go i usuwa)", SCIEZKA_STANU);
        return -1;
    }

    int zajete = 0;
    int rezerwa = 0;
    for(int j = 0; j < LICZBA_TYPOW; j++){
        if(licznik[j] < 0 || licznik[j] > P_MAX){
            blad_uzytkownika("plik %s: nieprawidłowa liczba sztuk P%d = %d", SCIEZKA_STANU, j + 1, licznik[j]);
            return -1;
        }
        zajete += licznik[j] * ROZMIAR_PODZESPOLU[j];
        if(licznik[j] == 0){
            rezerwa += ROZMIAR_PODZESPOLU[j];
        }
    }
    if(zajete > pamiec->kfg.P){
        blad_uzytkownika("zapisany stan zajmuje %d jednostek, a magazyn ma P = %d", zajete, pamiec->kfg.P);
        return -1;
    }
    if(!pamiec->kfg.bez_rezerwy && pamiec->kfg.P - zajete < rezerwa){
        blad_uzytkownika("zapisany stan narusza regułę rezerwy dla P = %d (opcja -C pomija go)", pamiec->kfg.P);
        return -1;
    }

    for(int j = 0; j < LICZBA_TYPOW; j++){
        pamiec->licznik[j] = licznik[j];
    }
    pamiec->zajete = zajete;
    stan_usun(); //stan jest jednorazowy
    return 1;
}

void stan_usun(void){
    if(unlink(SCIEZKA_STANU) == -1 && errno != ENOENT){
        blad_krytyczny("unlink (plik stanu)");
    }
}