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

void blad_krytyczny(const char *kontekst)
{
    int zapamietany_errno = errno;      /* snprintf mógłby zmienić errno */
    char opis[256];

    snprintf(opis, sizeof opis, "[%s] %s", nazwa_procesu, kontekst);
    errno = zapamietany_errno;
    perror(opis);

    if (funkcja_sprzatajaca != NULL) {
        void (*funkcja)(void) = funkcja_sprzatajaca;
        funkcja_sprzatajaca = NULL;     /* gdyby sprzątanie też zgłosiło błąd, nie zapętlamy się */
        funkcja();
    }
    exit(EXIT_FAILURE);
}