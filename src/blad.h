#ifndef BLAD_H
#define BLAD_H

//Nazwa procesu - dopisywana do komunikatów błędów
void blad_ustaw_nazwe(const char *nazwa);

//Błąd systemowy - czyszczenie i zakończenie programu
void blad_krytyczny(const char *kontekst) __attribute__((noreturn));

#endif