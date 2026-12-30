#!/bin/bash
# Sprawdza w logu, że taśma nigdy nie przekroczyła limitów K (sztuki) i M (masa)
# Użycie: testy/sprawdz_limity_tasmy.sh K M [logs/montownia.log]
K="$1"; M="$2"; plik="${3:-logs/montownia.log}"

grep -E "WYROB_NA_TASMIE|WYROB_ZDJETY" "$plik" | awk -v K="$K" -v M="$M" '
{
    for(i = 1; i <= NF; i++){
        if($i ~ /^sztuk_na_tasmie=/){ split($i, a, "="); s = a[2] }
        if($i ~ /^masa_na_tasmie=/){ split($i, a, "="); m = a[2] }
    }
    if(s > K || m > M) { bledy++; if (bledy <= 3) print "NARUSZENIE: " $0 }
    if(s > maxs) maxs = s
    if(m > maxm) maxm = m
    n++
}
END { printf "sprawdzono %d linii, naruszen limitow: %d (maksimum: %d sztuk z %d, masa %d z %d)\n", n, bledy + 0, maxs, K, maxm, M }'