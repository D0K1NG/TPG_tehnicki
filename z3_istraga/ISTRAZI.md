# Zadatak 1 - Istraži

## 1. Pitanja kupcu

1. __„Možete li poslati primjer logova i skripte?”__ – Možda ne fali 20 redaka, nego su samo poslani naknadno nakon rupe od 200 ms, što ukazuje na postojanje *flow control* mehanizma i moguć problem na strani PC-a. Dodatno, pregledom skripte može se saznati tko dodaje vremensku oznaku i postoji li logika za *flow control*.

2. __„Postoji li razlika u konfiguracijama računala u halama?”__ – Različita duljina UART kabela (sustav podložan EMF-u), drugačija konfiguracija OS-a (servisi koji prekidaju komunikaciju), drugačije napajanje mjernog uređaja, mrežna povezanost i mogućnost postojanja mrežnog diska.

3. __„Koji je tip motora i podudaraju li se smetnje s njegovim paljenjem ili promjenom brzine vrtnje (PLC log)?”__ – Motori s VFD pogonom mogu uzrokovati EMF smetnje i korupciju podataka poslanih okvira, a DOL motori mogu uzrokovati pad napona napajanja MCU-a, a time i njegovo resetiranje.

## 2. Hipoteze

__1. PC kasni s čitanjem__
Podatci nisu izgubljeni, već se aktivirao flow control mehanizam uzrokovan OS prekidima, antivirus skenom, mrežnim dijeljenjem itd.
 - __Test__: Provjeravaju se vremena Δt između linija i gleda se njihovo smanjenje nakon rupe od 200 ms.
 - __Potpis u logu__: Ako se Δt naglo promijeni za 200 ms i onda 20 linija dođe s identičnim vremenskim oznakama, test ukazuje na to da podatci nisu izgubljeni, već da se aktivirao flow control mehanizam.

__2. Gubitak podataka povezan s radom elektromotora__
Pokretanje elektromotora ili nagle promjene brzine vrtnje mogu izazvati elektromagnetske smetnje (EMI) na UART vodovima.
 - __Test__: Usporediti vremenske oznake ispada s odgovarajućim zapisima PLC-a koji upravlja elektromotorom.
 - __Potpis u logu__: Prekidi od približno 200 ms vremenski se podudaraju s pokretanjem elektromotora ili naglim promjenama brzine vrtnje. Moguća je pojava oštećenih ili nepotpunih redaka neposredno prije i nakon prekida.

__3. Zastoj periferije i reset mikrokontrolera zbog isteka watchdog timera__
Kratkotrajna smetnja zaustavlja rad ADC-a. Petlja za ispis nastavlja slati posljednji očitani uzorak sve do isteka watchdog timera (WDT), koji resetira mikrokontroler.
 - __Test__: Analizirati vrijednosti uzoraka neposredno prije svakog prekida i utvrditi broj uzastopnih ponavljanja iste vrijednosti i usporediti s vremenskim parametrom watchdog timera.
 - __Potpis u logu__: Neposredno prije prekida pojavljuje se niz identičnih vrijednosti u pravilnim razmacima od 10 ms. Trajanje ponavljanja približno je jednako pri svakom ispadu i odgovara vremenu isteka WDT-a.

__4. Reset mikrokontrolera zbog pada napona (brown-out) ili impulsnih smetnji__
Pri uključivanju ili isključivanju elektromotora kratkotrajan pad napona napajanja (VDD) može izazvati reset mikrokontrolera.
- __Test__: Pregledati posljednji redak prije svakog prekida i prvih nekoliko redaka nakon njega. Provjeriti pojavljuje li se nakon prekida isti obrazac kao pri pokretanju uređaja.
- __Potpis u logu__: Posljednji redak prije prekida može biti nedovršen i spojen s prvim retkom nakon ponovnog pokretanja. Moguća je pojava znaka NUL (0x00) ili pogreške uokviravanja (framing error) zbog nedefiniranog stanja TX pina tijekom reseta. Slijedi početna poruka uređaja ako je firmware ispisuje. Brojači i vrijeme rada uređaja (uptime) mogu ponovno krenuti od nule.

## 3. Eksperiment

Od kupca zatražiti vremenski usklađene logove mjernog uređaja i PLC-a koji upravlja elektromotorom. Usporediti učestalost ispada tijekom pokretanja i promjene brzine elektromotora s učestalošću ispada tijekom jednako dugih razdoblja ustaljenog rada i mirovanja.
- __H1__: Ispadi ne pokazuju sustavnu vremensku povezanost s radom elektromotora. Nakon prekida slijedi ubrzano čitanje zaostalih uzoraka.
- __H2__: Ispadi su učestaliji prilikom pokretanja ili promjene brzine elektromotora. Moguća je pojava oštećenih redaka bez naknadne nadoknade izgubljenih podataka.

## 4. Što bi me navelo na promjenu mišljenja?

Ako se ispadi pojavljuju podjednako često tijekom rada i potpunog isključenja elektromotora i njegova pogona, a propušteni uzorci naknadno stignu neoštećeni i pravilnim redoslijedom, prednost bih dao hipotezi H1.

## 5. Promjene u firmwareu

- __Redni broj uzorka (sequence counter)__ – svakom ADC uzorku prilikom uzorkovanja dodijeliti inkrementirajući redni broj. Time se može nedvosmisleno utvrditi nedostaju li uzorci, ponavljaju li se ili samo kasne s dolaskom na PC.

- __Zapis vremenskih intervala između uzoraka__ – mjerni uređaj u svakom UART okviru šalje vremenski interval od prethodnog ADC uzorkovanja, dok PC bilježi interval između primitaka UART okvira te interval između njihovih zapisa u log. Usporedbom triju intervala moguće je lokalizirati zastoj u uzorkovanju, komunikaciji ili zapisivanju u datoteku. Na mjernom uređaju nije potreban RTC, već samo tajmer.

- __Zapis uzroka reseta (reset cause logging)__ – pri svakom pokretanju mikrokontrolera očitati zastavice uzroka reseta i poslati ih preko UART-a (brownout, watchdog, software reset, power-on reset). Time se može utvrditi je li rupa u logu posljedica ponovnog pokretanja uređaja.
