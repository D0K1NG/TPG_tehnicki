
# Format okvira

Najvažnija stvar u procesu "packet framing" je odrediti jednoznačan način za prepoznavanje početka odnosno kraja okvira te sam se odlučio za primjenu COBS (engl. *consistent overhead bytes stuffing*) algoritma. Kraj svakog okvira označava se sa bajtom nula (`0x00`) te se slični bajtovi uklanjaju iz ostatka okvira [[COBS](https://en.wikipedia.org/wiki/Consistent_Overhead_Byte_Stuffing)].

Formati okvira:
```text
frame format A:             [COBS 1 B] [(PAYLOAD)] [CLASS + CRC-12: 2 B] [0x00 1 B]
frame format B:  [0x00 1 B] [COBS 1 B] [(PAYLOAD)] [CLASS + CRC-12: 2 B] [0x00 1 B]
```

| Klasa | Oznaka klase | Payload u redovnom prometu | Format | Trošak uokviravanja |
|---|---:|---:|---|---:|
| Telemetrija | `00` | 6 B | format A | 4 B |
| Konfiguracija | `01` | 4–12 B | format B | 5 B |
| Dijagnostički blok | `10` | 0–192 B | format B | 5 B |

Bolji pogled na bajtove bloka [CLASS + CRC-12]:
```text
Byte 1: [1 (fixed) bit | CLASS: 2 bits |  CRC: 5 bits ]
Byte 2: [          CRC: 7 bits         | 1 (fixed) bit]
```

Kako bi se izbjegla pojava `0x00` bajta u krajnjim slučajevima gdje je $CRC=0$, postavlja se po jedan fiksni tj. bit koji je uvijek 1.

Završni `0x00` označava kraj okvira, a prijamnik duljinu payloada dobiva COBS dekodiranjem.

# Checksum i izračun

Za detekciju pogrešaka (*checksum*) u prijenosu podataka koristi se CRC (engl. *cyclic redundancy check*).

Generatorski polinom CRC-a odabire se prema sljedećim zahtjevima.

- Najveća duljina okvira obuhvaćenog CRC provjerom, uključujući kontrolne bitove, iznosi $N = 256\,\mathrm{B}$.
- Detektiraju se sve jednobitne pogreške.
- Detektiraju se sve dvobitne pogreške.
- Detektiraju se sve pogreške u nizu (engl. *burst errors*) duljine do 8 bitova.

Neka je $G(x)$ generatorski polinom, $T(x)$ poslani okvir s CRC-om, $R(x)$ primljeni okvir, a $E(x)$ polinom pogreške. Svi su polinomi nad poljem $\mathrm{GF}(2)$. Prijamnik detektira pogrešku kada je ostatak pri dijeljenju primljenog okvira generatorskim polinomom različit od nule [[Mathematics of cyclic redundancy checks](https://en.wikipedia.org/wiki/Mathematics_of_cyclic_redundancy_checks#Formulation)]:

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
Dvobitna pogreška na položajima modelira se polinomom $E(x) = x^i + x^j = x^i \bigl(x^{j-i} + 1\bigr);  i < j$ gdje je razmak između promijenjenih bitova iznosi $d = j-i$.

Izdvajamo izraz $x^i$ za 1-bitne greške.


Najmanji $d$ za koji je polinom $x^d + 1$ djeljiv polinomom $G(x)$ upravo definira i njegov red. Primitivni polinomi stupnja $r$ imaju najveći mogući red od svih polinoma istog stupnja te se njihov red računa kao $e = 2^r - 1$.

U okviru od $8N$ bitova najveći je mogući razmak dvaju bita $8N - 1$. Za detekciju svih dvobitnih pogrešaka red plinoma G(x) mora zadovoljiti $e \geq 8N$ pa se stupanj određuje kao:

$$
\begin{aligned}
r_{\min} &= \left\lceil \log_{2}(8N + 1) \right\rceil
         &= \left\lceil \log_{2}(8 \cdot 256 + 1) \right\rceil
         &= 12
\end{aligned}
$$

### Detekcija pogrešaka u nizu
Pogreška u nizu modelira se polinomom $E(x) = x^i B(x)$. Faktor $x^i$ određuje položaj početka niza. Duljina $L$ obuhvaća sve bitne pozicije od prvog do posljednjeg promijenjenog bita. Zato za polinom $B(x)$ vrijedi $\deg B(x) = L - 1$.

Izdvajamo izraz $x^i$ za 1-bitne greške.

Detekcija pogreške u nizu duljine $L$ zajamčena je ako $G(x)$ zadovoljava dva uvjeta.

1. Stupanj polinoma zadovoljava $r \geq L$ pa je ostatak pri dijeljenju nenultog polinoma $B(x)$ polinomom $G(x)$ jednak samom $B(x)$.
2. Slobodni član polinoma jednak je jedinici ($G(0) = 1$).

## Izbor polinoma

S obzirom na prethodne izračune, odabran je polinom koji ispunjava sve uvjete [[Koopmanova tablica CRC polinoma](https://users.ece.cmu.edu/~koopman/crc/)]: 

CRC-12 `0x130F`, $G(x) = x^{12} + x^9 + x^8 + x^3 + x^2 + x + 1$, `0x987` u Koopmanovoj notaciji.

# Resynchronization

Prijamnik se ponovno sinkronizira na prvom graničniku (`0x00`). Nakon obrade ili odbacivanja okvira poništava duljinu primljenog sadržaja. Uzastopne graničnike ignorira. Ako se prijamni međuspremnik prepuni, prijamnik odbacuje sve daljnje bajtove do prvog graničnika, a zatim prijavljuje `WIRE_OVERFLOW`.

Broj bajtova do ponovne sinkronizacije računam od početka prvog cjelovitog, ispravnog okvira nakon prestanka smetnji. Dok smetnje traju, niz bajtova bez graničnika može biti proizvoljno dug.

| Prvi okvir nakon smetnji | Do ponovne sinkronizacije | Posljedica |
|---|---:|---|
| A (telemetrija, 6 B) | 6 + 4 = **10 B** | Prijamnik može spojiti zaostale bajtove s uzorkom i izgubiti taj uzorak. Završni graničnik uspostavlja sinkronizaciju. |
| B (svi ostali okviri) | **1 B** | Početni graničnik odvaja zaostale bajtove od novog okvira pa prijamnik može primiti cijeli okvir. |

Ako se ispravan promet nastavi bez novih smetnji, prijamnik može izgubiti najviše jedan ispravan okvir. U najgorem slučaju nakon izgubljenog telemetrijskog uzorka slijedi najveći dijagnostički blok. Do isporuke prvog cjelovitog ispravnog okvira tada prođe najviše **10 + (192 + 5) = 207 B**.

Izostavljanjem početnog graničnika u formatu A skraćujem prijenos uzorka s 1,050 ms na 0,955 ms pri 115200 bit/s i 11 bita po bajtu. Time ostaje oko 45 µs za početak prijenosa ako cijeli okvir mora biti poslan unutar 1 ms od akvizicije.

# Harness - ispis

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
