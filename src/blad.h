#ifndef BLAD_H
#define BLAD_H

//Nazwa procesu - dopisywana do komunikatów błędów
void blad_ustaw_nazwe(const char *nazwa);

//Funkcja wywoływana po błędzie krytycznym słóżąca do czyszczenia zarezerwowanych zasobów
void blad_ustaw_sprzatanie(void (*funkcja)(void));

//Błąd systemowy - czyszczenie i zakończenie programu
void blad_krytyczny(const char *kontekst) __attribute__((noreturn));

//Błąd użytkownika - program działa dalej
void blad_uzytkownika(const char *format, ...) __attribute__((format(printf, 1, 2)));

#endif