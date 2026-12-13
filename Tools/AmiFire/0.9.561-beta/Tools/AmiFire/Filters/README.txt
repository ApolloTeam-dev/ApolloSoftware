AmiFire - listy filtrow reklam (dodatek "Blokada reklam")

Wlacz dodatek: menu (puzzel obok menu) -> Blokada reklam.

Listy pobiera sam AmiFire: menu dodatkow -> Blokada reklam -> Ustawienia:
  - EasyList Polish (domyslnie wlaczona, ok. 160 KB po odchudzeniu),
  - Polskie Filtry Reklamowe (ok. 300 KB),
  - EasyList swiatowa (1,8 MB, ok. 2,5 MB RAM - tylko przy duzej pamieci).
Pobierane sa strumieniem i zapisywane tylko z regulami, ktore AmiFire rozumie.
Aktualizacja: co tydzien (domyslnie), co miesiac albo recznie ("Pobierz teraz").

Mozna tez wrzucic tu wlasne listy w tym formacie (pliki *.txt, do 3 MB).

AmiFire rozumie:
  ||host^              nie pobieraj niczego z tego serwera
  ||host/sciezka       adresy zaczynajace sie od host/sciezka
  @@||host^            wyjatek - serwer dozwolony
  ##.klasa  ###id      ukryj element na kazdej stronie
  wp.pl##.klasa        ukryj element tylko na wp.pl
Reszta regul (#?#, ##+js, :has itp.) jest pomijana.

custom.txt - reguly dopisane z menu: prawy przycisk na elemencie strony ->
"Zablokuj element...". "Wyzej" wybiera wiekszy element, ktory go zawiera.
Przywracanie: menu dodatkow -> Blokada reklam -> Ustawienia -> "Ukryte elementy" -> Przywroc
(albo skasuj linie reguly w custom.txt).
