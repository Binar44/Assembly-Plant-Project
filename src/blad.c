// blad.c - wspólna obsługa błędów dla całego projektu

#include "blad.h"
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

static const char *nazwa_procesu = "montownia";
static void (*funkcja_sprzatajaca)(void) = NULL;

void blad_ustaw_nazwe(const char *nazwa)
{
    nazwa_procesu = nazwa;
}

void blad_ustaw_sprzatanie(void (*funkcja)(void))
{
    funkcja_sprzatajaca = funkcja;
}

void blad_krytyczny(const char *kontekst)
{
    int zapamietany_errno = errno;
    char opis[256];

    snprintf(opis, sizeof opis, "[%s] %s", nazwa_procesu, kontekst);
    errno = zapamietany_errno;
    perror(opis);

    if (funkcja_sprzatajaca != NULL) {
        void (*funkcja)(void) = funkcja_sprzatajaca;
        funkcja_sprzatajaca = NULL; //gdy sprzątanie też zgłosi błąd, program nie zapętli się
        funkcja();
    }
    exit(EXIT_FAILURE);
}

void blad_uzytkownika(const char *format, ...)
{
    va_list argumenty;

    fprintf(stderr, "[%s] Błąd: ", nazwa_procesu);
    va_start(argumenty, format);
    vfprintf(stderr, format, argumenty);
    va_end(argumenty);
    fputc('\n', stderr);
}