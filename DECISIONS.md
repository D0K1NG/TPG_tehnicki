# z1_protokol - odluke

## 1. Odabir načina sinkronizacije okvira
Razmatrao sam format okvira sa startnim bajtom, oznakom klase, duljinom korisnih podataka i kontrolnim poljem (FCS). Nedostatak takvog pristupa je mogućnost pojave startnog bajta unutar korisnih podataka, što otežava ponovnu sinkronizaciju nakon gubitka ili oštećenja dijela okvira. Problem se može riješiti umetanjem dodatnih bajtova (engl. *byte stuffing*), ali takav pristup u najnepovoljnijem slučaju može udvostručiti duljinu korisnih podataka. Odabrao sam COBS algoritam jer za zadani raspon duljina korisnih podataka (0–192 B) ima konstantan trošak od jednog bajta i omogućuje upotrebu vrijednosti `0x00` kao jednoznačnog graničnika okvira. Time sam ujedno izostavio zasebno polje duljine, uz kompromis da prijamnik duljinu okvira saznaje tek primitkom graničnika. Dodatno, COBS algoritam je podigao i kompleksnost samog kodiranja i dekodiranja okvira.

## 2. Primjena dvaju formata okvira
Prvotno sam razmatrao jedinstven format okvira s početnim i završnim graničnikom za sve tri klase podataka. Međutim, uz trošak uokviravanja od 5 B, prijenos telemetrijskog uzorka od 6 B pri brzini od 115200 bit/s i konfiguraciji UART-a 8E1 trajao bi 1,050 ms, čime bi se prekoračilo zadano vremensko ograničenje od 1 ms. Zbog toga sam za telemetriju izostavio početni graničnik (format A), čime sam smanjio trošak uokviravanja na 4 B i vrijeme prijenosa na 0,955 ms. Cijena takvog pristupa je mogućnost gubitka jednog ispravnog telemetrijskog uzorka nakon prestanka smetnji te ponovna sinkronizacija nakon najviše 10 B. Za ostale okvire zadržao sam početni graničnik (format B), prihvaćajući dodatni bajt uokviravanja kako bih omogućio ponovnu sinkronizaciju već nakon prvog primljenog bajta ispravnog okvira.

## 3. Redoslijed COBS kodiranja i CRC provjere
Razmatrao sam izračun CRC-a prije i nakon COBS kodiranja. Odabrao sam izračun CRC-a nad COBS-kodiranim podacima jer jednobitna pogreška u kodnom bajtu COBS-a može prilikom dekodiranja uzrokovati promjene na više položaja unutar korisnih podataka. Provjerom CRC-a prije dekodiranja izbjegava se takva propagacija pogreške prije provjere ispravnosti. Ovakav pristup zahtijeva zasebno osiguravanje da kontrolni bajtovi ne sadržavaju vrijednost graničnika, što je ostvareno postavljanjem dvaju fiksnih bitova.

## 4. Širina i polinom CRC-a
Za otkrivanje svih dvobitnih pogrešaka u kodnoj riječi od 2048 bitova red polinoma mora biti najmanje 2048. CRC-8 i CRC-11 dosežu najviše 255 odnosno 2047, pa sam odabrao CRC-12 s polinomom `0x130F` reda 4095. CRC-16 pružio bi jaču zaštitu od slučajnih pogrešaka, ali bi zauzeo oba bajta predviđena za klasu i FCS te bi učinio slanje telemetrije ispod 1ms nemogućim.

## 5. Provjera poruka i isporuka
Ispitni program šalje i telemetriju od 36 B te konfiguraciju od 0 B. Zato za sve tri klase dopuštam 0–192 B, a provjeru uobičajenih duljina prepuštam aplikaciji. Jednosmjerna veza isključuje potvrde primitka. Izostavljanjem rednog broja štedim prostor, ali prijamnik ne može pouzdano utvrditi koliko je uzoraka izgubljeno.


## 6. Izbacivanje polja duljine
Izostavio sam polje duljine jer bi format B s njim imao 6 B troška uokviravanja, iznad dopuštenih 5 B. Prijamnik kraj okvira prepoznaje po 0x00, a duljinu payloada dobiva COBS dekodiranjem. Kompromis je da pogreška koja unutar okvira stvori 0x00 može prerano označiti kraj.

# z2_review - odluke

## 1. Zastavica `valid` pri kalibraciji
Isprva sam razmatrao označiti nalaz o `calib_set()` i `calib_apply()` kao `BUG` jer `calib_apply()` postavlja zastavicu `valid` samo u lokalnoj kopiji kalibracijskih podataka. Prema ugovoru, parametri kalibracije učitavaju se pri pokretanju, a u kodu sam provjerio da `sensor_loop()` kalibrira svaki uspješno očitani uzorak neovisno o vrijednosti zastavice `valid`. Zato sam nalaz označio kao `NIJE BUG` jer je kopija parametara dovoljna za izračun.

# z3_istraga - odluke

### 1. Otvaranje nove datoteke na računalu
Razmotrio sam mogućnost da skripta pri otvaranju nove datoteke privremeno prestane čitati UART. U 200 ms pristigne 20 redaka, pa bi se prijamni međuspremnik mogao prepuniti ako za njih nema mjesta i kontrola toka nije aktivna. Ako skripta otvara novu datoteku nakon fiksnog broja redaka, pri 100 redaka u sekundi očekivao bih pravilne razmake između otvaranja. Zbog nepravilnih ispada toj sam hipotezi dao niži prioritet, ali bih je ponovno razmotrio ako se prekidi podudaraju s promjenama datoteka.

### 2. Razlike između uređaja

U početku sam posumnjao na razliku između dvaju mikrokontrolera jer su ispadi prijavljeni samo u jednoj hali. Kako su uređaji u zadatku opisani kao identični, prednost sam dao usporedbi skripti, postavki serijskog porta i ožičenja. Zamjenu uređaja između hala ostavio bih za kasnije jer zahtijeva odlazak na teren, a pokazala bi prati li problem uređaj ili ostaje u istoj hali.
