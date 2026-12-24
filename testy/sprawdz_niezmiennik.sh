#!/bin/bash
# Sprawdza w logu symulacji niezmiennik reguły rezerwy - wolne miejsce >= suma rozmiarów typów, których aktualnie brakuje w magazynie.
# Użycie: testy/sprawdz_niezmiennik.sh [logs/montownia.log]
plik="${1:-logs/montownia.log}"

grep -E "DOSTAWA_OK|KOMPLET_POBRANY" "$plik" | awk '{
    for(i = 1; i <= NF; i++){
        if($i ~ /^P[1-4]=/){ split($i, a, "="); c[substr(a[1], 2)] = a[2] }
        if($i ~ /^wolne=/){ split($i, a, "="); w = a[2] }
    }
    rezerwa = (c[1]==0 ? 1 : 0) + (c[2]==0 ? 2 : 0) + (c[3]==0 ? 3 : 0) + (c[4]==0 ? 3 : 0)
    if(w < rezerwa){ bledy++; if(bledy <= 3) print "NARUSZENIE: " $0 }
    n++
}
END { printf "sprawdzono %d linii, naruszen niezmiennika: %d\n", n, bledy + 0 }'
