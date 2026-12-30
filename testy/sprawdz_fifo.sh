#!/bin/bash
# Sprawdza kolejnosc FIFO: numery wyrobow zdejmowanych z tasmy musza tworzyc ciag 1, 2, 3, ...
# Użycie: testy/sprawdz_fifo.sh [logs/montownia.log]
plik="${1:-logs/montownia.log}"

grep "WYROB_ZDJETY" "$plik" | awk '
{
    for(i = 1; i <= NF; i++){
        if($i ~ /^id=/){ split($i, a, "="); id = a[2] }
    }
    n++
    if(id != n){ bledy++; if(bledy <= 3) print "ZLA KOLEJNOSC: oczekiwano " n ", jest " id }
}
END { printf "sprawdzono %d wyrobow, odchylen od kolejnosci FIFO: %d\n", n, bledy + 0 }'