#ifndef LOGGER_H
#define LOGGER_H

#define KOLOR_RESET "\033[0m"
#define KOLOR_DYREKTOR "\033[1;35m"
#define KOLOR_DOSTAWCA "\033[36m"
#define KOLOR_PRACOWNIK "\033[33m"
#define KOLOR_KIEROWCA "\033[32m"

//Nazwa roli w logu i kolor wyjścia w terminalu
void logger_ustaw_role(const char *rola, const char *kolor);


//Otwiera plik logu. Dyrektor wywołuje z obetnij = 1 (nowy log), pozostałe procesy z obetnij = 0 (dopisują na końcu). semid to zbiór z SEM_LOG
void logger_otworz(int semid, int obetnij);

//Zapisuje jedną linię do pliku logu i do terminalu
void loguj(const char *zdarzenie, const char *format, ...) __attribute__((format(printf, 2, 3)));

#endif