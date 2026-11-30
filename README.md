# \# Montownia

# 

# | | |

# |---|---|

# | \*\*Temat\*\* | 18 – Montownia |

# | \*\*Autor\*\* | `Bednarczyk Tomasz` |

# | \*\*Środowisko\*\* | Linux, język C |

# | \*\*Repozytorium GitHub\*\* | `https://github.com/Binar44/Assembly-Plant-Project/` |

# 

# \---

# 

# \## Opis projektu

# 

# W hali produkcyjnej (montowni) znajdują się: magazyn na podzespoły, dwa stanowiska montażowe oraz taśma transportująca gotowe wyroby na rampę, z której ciężarówki rozwożą je do odbiorców.

# 

# Cztery typy podzespołów P1, P2, P3 i P4 przechowywane są w magazynie o pojemności P jednostek. Podzespół P1 zajmuje jedną jednostkę, P2 dwie, a P3 i P4 po trzy. Podzespoły pochodzą z 4 niezależnych źródeł (każde dostarcza jeden typ, po jednej sztuce) i są dostarczane w nieokreślonych momentach czasu. Fabryka przyjmuje do magazynu maksymalnie dużo podzespołów dla zachowania płynności produkcji.

# 

# W hali znajdują się dwa stanowiska montażowe S1 i S2. Podzespoły są pobierane z magazynu i przenoszone na stanowiska. Na stanowisku S1 składane są wyroby z podzespołów P1, P2 i P3, a na stanowisku S2 z podzespołów P2, P3 i P4 (każdy wyrób zużywa po jednej sztuce każdego z trzech podzespołów). Masa wyrobu jest sumą rozmiarów jego podzespołów: wyrób z S1 ma masę 6, a z S2 masę 8. Gotowe wyroby pracownicy odkładają na taśmę transportową najszybciej jak to możliwe.

# 

# Taśma może przetransportować w danej chwili maksymalnie K sztuk wyrobów. Jednocześnie ma ograniczony udźwig: maksymalnie M jednostek masy, tak że niedopuszczalne jest położenie samych wyrobów ze stanowiska S2 (8K > M). Wyroby „zjeżdżające” z taśmy trafiają od razu na ciężarówkę, dokładnie w takiej kolejności, w jakiej zostały położone na taśmie.

# 

# Na końcu taśmy stoi ciężarówka o ładowności L (liczonej w sztukach wyrobów), którą należy zawsze załadować do pełna. Po jej zapełnieniu na jej miejsce pojawia się natychmiast (jeżeli jest dostępna) nowa. Łączna liczba ciężarówek wynosi N, każda o ładowności L. Ciężarówki rozwożą wyroby i po losowym czasie Ti wracają do montowni.

# 

# Dyrektor może wydać następujące polecenia:

# 

# \- \*\*polecenie\_1\*\* – magazyn kończy pracę: przestaje przyjmować dostawy (dostawcy kończą). Zgromadzony zapas jest nadal wydawany, a stanowisko kończy pracę, gdy nie może już złożyć kompletu.

# \- \*\*polecenie\_2\*\* – montownia kończy pracę: pracownicy obu stanowisk dokańczają bieżący wyrób i kończą montaż, kierowcy rozwożą resztę z taśmy. Dostawcy dowożą podzespoły do zapełnienia magazynu.

# \- \*\*polecenie\_3\*\* – magazyn i montownia kończą pracę jednocześnie. Aktualny stan magazynu zostaje zapisany w pliku, a po ponownym uruchomieniu jest z niego odtwarzany.

# \- \*\*polecenie\_4\*\* – ciężarówka, która w danym momencie stoi przy taśmie, odjeżdża z niepełnym ładunkiem.

# \- \*\*polecenie\_5\*\* – pracownik wskazanego stanowiska (S1 lub S2) kończy pracę po dokończeniu bieżącego wyrobu.

# 

# Ciężarówki kończą pracę po rozwiezieniu wszystkich wyprodukowanych wyrobów (ostatni kurs może być niepełny).

# 

# Dodatkowo, w trakcie działania symulacji można zmieniać \*\*mnożnik czasu\*\*: wszystkie czasy symulacji (odstępy dostaw, czas montażu, czas rejsu ciężarówki) są dzielone przez mnożnik (np. przy mnożniku 10 czas 5 s skraca się do 0,5 s). Zmiana działa od razu, także na procesy, które w tej chwili czekają.

# 

# Parametry P, K, M, L, N i mnożnik czasu podawane są przy uruchomieniu i sprawdzane (m.in. P ≥ 9, K ≥ 2, 8 ≤ M < 8K).

# 

# \*\*Zadanie.\*\* Napisać programy symulujące działanie montowni: Dyrektor, Dostawca, Pracownik (stanowiska montażowego) i Kierowca (ciężarówki). Każdy uczestnik symulacji jest osobnym procesem. Raport z przebiegu symulacji (logi) zapisywany jest w pliku tekstowym.

# 

# \---

# 

# \## Testy

# 

# Po zakończeniu każdego testu sprawdzane jest dodatkowo, że nie pozostał żaden proces symulacji, że `ipcs` nie pokazuje pozostawionych zasobów oraz że Dyrektor zakończył się z kodem 0.

# 

# \### Test 1 – Brak zakleszczenia magazynu

# 

# Magazyn o minimalnej pojemności (P = 9, a w drugim przebiegu P = 20), a dostawca P1 dostarcza bardzo szybko, podczas gdy pozostali wolno. Przy naiwnej implementacji magazyn zapełniłby się samym P1 i produkcja stanęłaby. Magazyn przyjmuje dostawę tylko wtedy, gdy zostaje miejsce na brakujące typy podzespołów.

# \*\*Oczekiwany wynik:\*\* produkcja trwa bez przerwy (żadnego 30-sekundowego okna czasu symulacji bez nowego wyrobu). Kontrola negatywna: ten sam scenariusz z wyłączoną regułą (opcja diagnostyczna) kończy się zakleszczeniem.

# 

# \### Test 2 – Limity taśmy: liczba sztuk K i udźwig M

# 

# K = 10, M = 70, jedna ciężarówka w długim rejsie, więc taśma się zapełnia. Najpierw pracują oba stanowiska, potem tylko S2 (polecenie\_5 dla S1).

# \*\*Oczekiwany wynik:\*\* na taśmie nigdy nie ma więcej niż 10 sztuk ani więcej niż 70 jednostek masy. Gdy pracuje tylko S2, taśma zatrzymuje się na 8 sztukach (masa 64), mimo że K = 10 – działa limit masy.

# 

# \### Test 3 – Wyczerpanie ciężarówek: taśma staje bez zakleszczenia i bez aktywnego czekania

# 

# N = 2, długie rejsy: obie ciężarówki są w trasie, taśma się zapełnia i pracownicy muszą czekać.

# \*\*Oczekiwany wynik:\*\* czekający pracownicy są w stanie uśpienia i nie zużywają procesora (poniżej 1% CPU), a po powrocie ciężarówki praca wznawia się automatycznie.

# 

# \### Test 4 – Kontrolowane zakończenie (polecenie\_1 i polecenie\_2) i bilans produkcji

# 

# Scenariusz A: polecenie\_1 w trakcie pracy. Scenariusz B: polecenie\_2, a po nim polecenie\_1.

# \*\*Oczekiwany wynik:\*\* wszystkie procesy kończą się same w oczekiwanej kolejności (po poleceniu\_2 dostawcy dowożą do zapełnienia magazynu i czekają, aż do polecenia\_1), a liczba wyprodukowanych wyrobów jest równa liczbie wyrobów wywiezionych przez ciężarówki.

