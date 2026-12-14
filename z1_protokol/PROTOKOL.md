# Zadatak 1 - Protokol

# Format okvira
## Ograničenje troška uokviravanja
Najveći dopušteni trošak uokviravanja iznosi `5 B`. U nekim slučajevima trošak mora biti manji. Pretpostavlja se da se vremensko ograničenje od `1 ms` odnosi samo na telemetriju jer se jedino ona uzorkuje. Pri brzini prijenosa od 115200 bit/s i postavci UART-a 8E1 svaki bajt na žici zauzima 11 bitova, pa za telemetriju najveći dopušteni trošak uokviravanja iznosi `4 B`.

$$
t_{\mathrm{TX}} = \frac{N_{\mathrm{frame size}} \cdot 11}{115200}
$$

| Svojstvo | Format A | Format B |
|---|---:|---:|
| Trošak uokviravanja | 4 B | 5 B |
| Vrijeme prijenosa telemetrije | 0,955 ms | 1,050 ms |

## Formati po klasama
Primjenjuju se dva formata ovisno o klasi korisnih podataka (*payload*). Za telemetriju se primjenjuje format s manjim troškom uokviravanja kako bi se zadovoljio uvjet od `1 ms`.
```text
format okvira A:                  [COBS 1 B] [(PAYLOAD)] [CLASS + CRC-12: 2 B] [DELIMITER 1 B]
format okvira B:  [DELIMITER 1 B] [COBS 1 B] [(PAYLOAD)] [CLASS + CRC-12: 2 B] [DELIMITER 1 B]
```

| Klasa | Oznaka klase | Payload u redovnom prometu | Format | Trošak uokviravanja |
|---|---:|---:|---|---:|
| Telemetrija | `00` | 6 B | format A | 4 B |
| Konfiguracija | `01` | 4–12 B | format B | 5 B |
| Dijagnostički blok | `10` | 0–192 B | format B | 5 B |

Raspored bitova u dvobajtnom polju `CLASS + CRC-12`
```text
Byte 1: [1 (fixed) bit | CLASS: 2 bits |  CRC: 5 bits ]
Byte 2: [          CRC: 7 bits         | 1 (fixed) bit]
```

Kako bi se izbjegla pojava bajta `0x00` u slučajevima u kojima su `CLASS = 0` i `CRC = 0`, u svakom se bajtu po jedan fiksni bit postavlja na `1`.

## Redoslijed uokviravanja

### Kodiranje

| Korak | Prikaz okvira |
|---|---|
| 1. Kodiranje COBS-om | `[COBS: 1 B] [PAYLOAD: N B]` |
| 2. Privremeno dodavanje klase | `[COBS: 1 B] [PAYLOAD: N B] [CLASS: 1 B]` |
| 3. Izračun CRC-a | `[COBS: 1 B] [PAYLOAD: N B] [CLASS: 1 B]` |
| 4. Pakiranje klase i CRC-a | `[COBS: 1 B] [PAYLOAD: N B] [CLASS + CRC-12: 2 B]` |
| 5. Postavljanje fiksnih bitova | `[COBS: 1 B] [PAYLOAD: N B] [1 + CLASS + CRC-12 + 1: 2 B]` |
| 6. Dodavanje završnog graničnika | `[COBS: 1 B] [PAYLOAD: N B] [1 + CLASS + CRC-12 + 1: 2 B] [0x00: 1 B]` |

### Dekodiranje

| Korak | Prikaz sadržaja |
|---|---|
| 1. Uklanjanje završnog graničnika | `[COBS: 1 B] [PAYLOAD: N B] [1 + CLASS + CRC-12 + 1: 2 B]` |
| 2. Izdvajanje klase i primljenog CRC-a | `[COBS: 1 B] [PAYLOAD: N B] [1 + CLASS + CRC-12 + 1: 2 B]` |
| 3. Ponovni izračun i usporedba CRC-a | `[COBS: 1 B] [PAYLOAD: N B] [CLASS: 1 B]` |
| 4. Provjera duljina blokova COBS-a | `[COBS: 1 B] [PAYLOAD: N B]` |
| 5. Dekodiranje COBS-om | `[PAYLOAD: N B]` |
| 6. Provjera duljine i isporuka | `[PAYLOAD: N B]` |

# Sinkronizacija
Pri uokviravanju važno je jednoznačno odrediti granice okvira. Za to je odabran COBS (engl. *Consistent Overhead Byte Stuffing*). Na kraj svakog okvira dodaje se graničnik (engl. *delimiter*) `0x00`. COBS kodira razmake između nultih bajtova kako bi prijamnik pri dekodiranju mogao obnoviti nulte bajtove na izvornim mjestima. Kodirani sadržaj zato ne sadrži `0x00`. [Consistent Overhead Byte Stuffing](https://en.wikipedia.org/wiki/Consistent_Overhead_Byte_Stuffing)

Dodatna je prednost to što graničnik `0x00` označava kraj okvira, pa se može izostaviti zasebno polje duljine. Budući da kodiranje COBS-om za dopuštene duljine korisnih podataka uvijek dodaje jedan bajt, duljina korisnih podataka određuje se izrazom $N=M-3$, pri čemu je $M$ broj primljenih nenultih bajtova između graničnika. Time se štedi jedan bajt uokviravanja.

# Resinkronizacija

Prijamnik pohranjuje pristigle bajtove u međuspremnik sve do primitka graničnika (`0x00`), nakon čega provjerava ispravnost primljenog okvira. Neovisno o ishodu provjere, poništava duljinu pohranjenog sadržaja i započinje prijam sljedećeg okvira. Uzastopne graničnike ignorira.

## Maksimalan broj bajtova do odluke

Najveća dopuštena duljina okvira na komunikacijskom kanalu iznosi:

$$
N_{\max} = N_{\mathrm{payload,max}} + N_{\mathrm{overhead,max}}
= 192 + 5 = 197\,\mathrm{B}
$$

Prijamnik donosi odluku o prihvaćanju ili odbacivanju započetog okvira
najkasnije nakon primitka 197 bajtova, računajući od prvog nenultog bajta.
Ako unutar tog broja bajtova ne primi graničnik, prijamnik postavlja
zastavicu prekoračenja kapaciteta međuspremnika (engl. *overflow flag*) i __odbacuje sve daljnje
bajtove do primitka prvog graničnika__.

## Oporavak nakon smetnji

Broj bajtova do ponovne sinkronizacije računa se od početka prvog
cjelovitog ispravnog okvira nakon prestanka smetnji. Dok smetnje traju,
niz bajtova bez graničnika može biti proizvoljno dug:

__Format A:__
```text
[SMEĆE 15 B][COBS 1 B][PAYLOAD 6 B][CLASS + CRC 2 B][00]
            |<----------- Format A: 10 B ------------->|
```

__Format B:__
```text
[SMEĆE 15 B][00][COBS + PAYLOAD + CRC][00]
            ↑  ↑
            │  Ponovna sinkronizacija
            Početak brojanja
```

| Prvi okvir nakon smetnji | Do ponovne sinkronizacije | Obrazloženje |
|---|---:|---|
| A (telemetrija, 6 B) | 6 + 4 = **10 B** | Zaostali bajtovi mogu se spojiti s prvim ispravnim okvirom, što može uzrokovati njegov gubitak. Završni graničnik ponovno uspostavlja sinkronizaciju. |
| B (svi ostali okviri) | **1 B** | Početni graničnik odvaja zaostale bajtove od novog okvira i omogućuje njegov prijam u cijelosti. |

Uz pretpostavku nastavka ispravnog prijenosa bez novih smetnji,
prijamnik može izgubiti najviše jedan ispravan okvir.

Najnepovoljniji slučaj nastupa kada nakon izgubljenog telemetrijskog
uzorka slijedi dijagnostički blok najveće dopuštene duljine. Maksimalan
broj bajtova do isporuke prvog cjelovitog ispravnog okvira tada iznosi:

$$
N_{\mathrm{oporavak,max}} = (6 + 4) + (192 + 5) = 207\,\mathrm{B}
$$

# FCS i izračun

Kontrolna vrijednost okvira (engl. *frame check sequence*, FCS) računa se CRC-om (engl. *cyclic redundancy check*) radi otkrivanja pogrešaka u prijenosu.

Generatorski polinom CRC-a odabire se prema sljedećim zahtjevima.

- Najveća duljina okvira obuhvaćenog provjerom CRC-a, uključujući kontrolne bitove, iznosi $N = 256\,\mathrm{B}$.
- Detektiraju se sve jednobitne pogreške.
- Detektiraju se sve dvobitne pogreške.
- Detektiraju se sve pogreške u nizu (engl. *burst errors*) duljine do 8 bitova.

Neka je $G(x)$ generatorski polinom, $T(x)$ poslani okvir s CRC-om, $R(x)$ primljeni okvir, a $E(x)$ polinom pogreške. Svi su polinomi nad poljem $\mathrm{GF}(2)$. Prijamnik detektira pogrešku kada je ostatak pri dijeljenju primljenog okvira generatorskim polinomom različit od nule. [Mathematics of cyclic redundancy checks](https://en.wikipedia.org/wiki/Mathematics_of_cyclic_redundancy_checks#Formulation)

$$
R(x) \bmod (G(x)) \ne 0
$$

Uvrštavanjem izraza $R(x) = T(x) + E(x)$ uvjet poprima oblik

$$
\bigl(T(x) \bmod (G(x)) + E(x) \bmod (G(x))\bigr) \bmod (G(x)) \ne 0
$$

Budući da za ispravno formirani okvir vrijedi $T(x) \bmod (G(x)) = 0$, uvjet se svodi na

$$
E(x) \bmod (G(x)) \ne 0
$$

### Detekcija jednobitnih pogrešaka
Jednobitna pogreška modelira se polinomom $E(x) = x^i$, gdje je $i$ položaj promijenjenog bita.

Da bi uvjet $E(x) \bmod (G(x)) \ne 0$ vrijedio za svaku jednobitnu pogrešku, dovoljno je da $G(x)$ zadovoljava dva uvjeta.

1. Stupanj $r$ generatorskog polinoma iznosi barem jedan ($r \geq 1$).
2. Slobodni član polinoma jednak je jedinici ($G(0) = 1$).

### Detekcija dvobitnih pogrešaka
Dvobitna pogreška na položajima $i$ i $j$ modelira se polinomom $E(x) = x^i + x^j = x^i \bigl(x^{j-i} + 1\bigr)$, pri čemu je $i < j$. Razmak između promijenjenih bitova iznosi $d = j-i$.

Nakon izdvajanja faktora $x^i$ preostali faktor ovisi o razmaku $d$. Red polinoma $G(x)$ jest najmanji pozitivan $d$ za koji je polinom $x^d + 1$ djeljiv polinomom $G(x)$. Primitivni polinomi stupnja $r$ imaju najveći mogući red među polinomima istog stupnja, a taj red iznosi $e = 2^r - 1$.

U okviru od $8N$ bitova najveći je mogući razmak između dvaju bitova $8N - 1$. Za detekciju svih dvobitnih pogrešaka red polinoma $G(x)$ mora zadovoljiti uvjet $e \geq 8N$, pa za najmanji stupanj polinoma vrijedi

$$
\begin{aligned}
r_{\min} &= \left\lceil \log_{2}(8N + 1) \right\rceil
         &= \left\lceil \log_{2}(8 \cdot 256 + 1) \right\rceil
         &= 11.0007
         \approx 12
\end{aligned}
$$

### Detekcija pogrešaka u nizu
Pogreška u nizu modelira se polinomom $E(x) = x^i B(x)$. Faktor $x^i$ određuje položaj početka niza. Duljina $L$ obuhvaća sve bitne pozicije od prvog do posljednjeg promijenjenog bita. Zato za polinom $B(x)$ vrijedi $\deg B(x) = L - 1$.

Detekcija pogreške u nizu duljine $L$ zajamčena je ako $G(x)$ zadovoljava dva uvjeta.

1. Stupanj polinoma zadovoljava $r \geq L$ pa je ostatak pri dijeljenju nenultog polinoma $B(x)$ polinomom $G(x)$ jednak samom $B(x)$.
2. Slobodni član polinoma jednak je jedinici ($G(0) = 1$).

## Izbor polinoma

Za detekciju svih jednobitnih pogrešaka i svih pogrešaka u nizu duljine do 8 bitova dovoljan je generatorski polinom stupnja $r \geq 8$ sa slobodnim članom $G(0) = 1$. Najstroži uvjet proizlazi iz zahtjeva za detekciju svih dvobitnih pogrešaka u kodnoj riječi duljine do 256 B, prema kojem red polinoma mora zadovoljavati uvjet $e \geq 2048$.

Na temelju prethodnih izračuna odabran je **primitivni generatorski polinom 12. stupnja**, čiji red iznosi $e = 2^{12} - 1 = 4095$, čime su zadovoljena sva tri uvjeta.

Odabrani polinom CRC-12 `0x130F` tj. `0x987` u Koopmanovoj notaciji ([tablica CRC polinoma](https://users.ece.cmu.edu/~koopman/crc/)) glasi:

$$
G(x) = x^{12} + x^9 + x^8 + x^3 + x^2 + x + 1
$$

# Kompromisi

## 1. Pogreške koje mogu proći provjeru
Granice okvira određuju se prema graničniku `0x00`. Ako zbog promjene bitova tijekom prijenosa neki bajt unutar okvira poprimi vrijednost `0x00`, prijamnik može jedan oštećeni okvir protumačiti kao dva zasebna okvira. Budući da različite poruke mogu imati jednaku vrijednost CRC-a, postoji mogućnost da jedan ili oba nastala fragmenta uspješno prođu CRC provjeru. Time se gube prethodno dokazana jamstva detekcije pogrešaka jer ona pretpostavljaju očuvane granice okvira.

Moguće rješenje je uvođenje dodatno zaštićenog polja duljine okvira koje bi prijamniku omogućilo neovisnu provjeru očekivanog položaja graničnika. Međutim, dodavanjem jednog bajta u postojeći format A vrijeme prijenosa telemetrijskog uzorka povećalo bi se s 0,955 ms na 1,050 ms, čime bi se prekoračio vremenski zahtjev od 1 ms, dok bi se u formatu B prekoračio dopušteni trošak uokviravanja od 5 B. Zbog navedenih ograničenja polje duljine izostavljeno je iz obaju formata uz prihvaćanje opisanog ograničenja detekcije pogrešaka.

## 2. Izostavljanje početnog graničnika
Izostavljanjem početnog graničnika u formatu A skraćuje se vrijeme
prijenosa telemetrijskog uzorka s 1,050 ms na 0,955 ms, čime se
zadovoljava vremenski zahtjev od 1 ms na slobodnom komunikacijskom
kanalu. Takav pristup produljuje ponovnu sinkronizaciju i može dovesti
do gubitka jednog telemetrijskog uzorka nakon smetnji.

# Rezultati

== 1. Trosak uokviravanja po okviru (budzet: <= 5 B) ==
   sve sto nije payload: zaglavlje, oznaka klase, provjera, escape,
   delimiter... Mjeri se za cetiri sadrzaja, jer escape sheme ovise
   o podacima. Brojevi su bajtovi uokviravanja.

   payload   uzorak    0x00      0xFF      spec      sud
     6 B      4 B       4 B       4 B       4 B      OK
    12 B      5 B       5 B       5 B       5 B      OK
    36 B      5 B       5 B       5 B       5 B      OK
   192 B      5 B       5 B       5 B       5 B      OK

   Budzet je 5 B po okviru, neovisno o sadrzaju. Ako tvoj format
   negdje potrosi 6 B, ne prolazi — ma koliko to bilo rijetko.

== 2. Ostale klase (round-trip mora proci, budzet isto) ==
   klasa 1,   0 B : OK, uokviravanje 5 B
   klasa 2,   0 B : OK, uokviravanje 5 B
   klasa 1,   4 B : OK, uokviravanje 5 B
   klasa 2,   4 B : OK, uokviravanje 5 B
   klasa 1,   8 B : OK, uokviravanje 5 B
   klasa 2,   8 B : OK, uokviravanje 5 B
   klasa 1,  12 B : OK, uokviravanje 5 B
   klasa 2,  12 B : OK, uokviravanje 5 B
   klasa 1, 192 B : OK, uokviravanje 5 B
   klasa 2, 192 B : OK, uokviravanje 5 B

== 3. Kapacitet veze na 115200 8E1 (informatvno) ==
   11 bita po bajtu -> 10472.7 B/s sirovog UART-a
   jedan uzorak: 6 B payloada + 4 B uokviravanja = 10 B
   50 Hz -> 500 B/s = 4.77 % kanala; ostatak je rezerva
   (kanala ima 20-ak puta vise nego sto treba — budzet iz
   zahtjeva 2 nije o kapacitetu, nego o tome koliko je okvir dugacak.)

== 4. Neotkrivene jednobitne greske (okvir 36 B payloada) ==
   okvir 41 B = 328 bitova; neotkrivenih: 0

== 5. Neotkrivene dvobitne greske (20000 parova, seed 1) ==
   neotkrivenih: 0 / 20000

== 6. Resync: smece izmedju okvira ==
   smece  1 B + 4 okvira -> dekodirano 4/4, odbaceno 1
   smece  3 B + 4 okvira -> dekodirano 4/4, odbaceno 1
   smece  7 B + 4 okvira -> dekodirano 4/4, odbaceno 1
   smece 17 B + 4 okvira -> dekodirano 4/4, odbaceno 1
   smece 40 B + 4 okvira -> dekodirano 4/4, odbaceno 1
   ukupno nakon smeca: 20/20 okvira

== 7. Fuzz: 100000 slucajnih bajtova, pa tri okvira ==
   petlja se vratila; nakon 100k smeca dekodirano 3/3 okvira

== 8. Encode u premali buffer mora vratiti 0 ==
   wire_encode(12 B u 4 B buffera) = 0 (0, OK)

== REZULTAT: OK ==
