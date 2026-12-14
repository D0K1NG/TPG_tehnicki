# Zadatak 2 · Pregled koda `sensor_loop_v2.c`

| Linija | Oznaka | Težina | Mehanizam | Okidač | Domet | Popravak | Compiler |
|---|---|---|---|---|---|---|---|
|135 | BUG | K | bulk_flush() krši ugovor `len ≤ 64`. Poziva se tx_send_block(g_bulk, (uint16_t)sizeof g_bulk) te se unutar funkcije duljina podataka iz g_bulk pretvara iz uint16_t u uint8_t. Međutim, 300u ne stane u uint8_t pa se na kraju pošalje samo 44 B (odbacuje se 8 bitova s MSB strane), što uzrokuje povremene gubitke podataka. | Svaki poziv funkcije bulk_flush() | UART dobiva 44 B. Za puni blok nedostaje 256 B pa se podatci gube. | Slati najviše po 64 B. Potrebno je pratiti duljinu g_bulk i po potrebi ga rascjepkati (4 × 64 B + 44 B). | tiho
|164 - 165 | BUG | K | sensor_loop() šalje okvir preko UART-a pozivom funkcije tx_send_block() prije nego što se u frame_seal() postavi CRC za okvir. | Svaki uspješan poziv funkcije sensor_read() | Primatelj dobiva uzorak bez CRC-a. | Premjestiti frame_seal() prije slanja | tiho |
| 78 - 79 | BUG | K | sscanf(line, "%s %d", name, &gain) pohranjuje gain u int. Gain se zatim casta u uint8_t pa se gube podatci (ostaje samo 8 bitova s LSB strane). | Upis pojačanja većeg od 256 u konfiguraciju | g_cfg.gain može biti 0, a cfg_load() prihvaća zapis bez pogreške. | Ograničiti moguće vrijednosti za pojačanje | tiho
|61 - 73| NIJE BUG | V | calib_set() označava da je kalibracija mjerenja temperature obavljena, a calib_apply() modificira vrijednost g_cal.valid umjesto reference. | Poziv funkcije calib_apply() | Nema | calib_apply() treba uzimati referencu na calib_s, a u liniji 65 treba upisati `g_cal.valid = 0u;`. | tiho

## Sumnje
/
