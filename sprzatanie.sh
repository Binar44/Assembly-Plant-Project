#!/bin/bash
pkill -KILL -x 'dyrektor|dostawca|pracownik|kierowca' 2>/dev/null
sleep 0.3
uzytkownik="$(id -un)"
for typ in m s q; do
    for id in $(ipcs -$typ | awk -v u="$uzytkownik" '$3 == u { print $2 }'); do
        ipcrm -$typ "$id"
    done
done
echo "Procesy: $(pgrep -c -x 'dyrektor|dostawca|pracownik|kierowca'); zasoby IPC użytkownika $uzytkownik: $(ipcs | awk -v u="$uzytkownik" '$3 == u' | wc -l)"