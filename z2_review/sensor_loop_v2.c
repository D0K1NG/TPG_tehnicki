/* -----------------------------------------------------------------------------
 * sensor_loop_v2.c — izvod iz projekta "SL-200", STM32L0 / Cortex-M0+, GCC 12
 *
 * Ovo je dio stvarnog koda, skracen na jednu datoteku. Kompajlira se, ali
 * periferija je stubovana (board.h). Uredjaj u polju "ponekad" gubi uzorke,
 * ispisuje pogresne vrijednosti i povremeno se resetira.
 *
 * Zadano: g_cal je punjen iz NVRAM-a pri bootu i vrijedi do sljedeceg boota.
 * Ugovor za tx_send_block(): len <= 64. Ugovor za cfg_parse(): linija iz
 * NVRAM-a, max 40 znakova, oblik "<ime> <gain>".
 * -------------------------------------------------------------------------- */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include "board.h"

#define SAMPLE_BYTES   6u
#define FRAME_MAX      72u
#define BULK_MAX       300u

typedef struct {
    int16_t  temp_x100;
    uint16_t press_pa;
    uint16_t flags;
} sample_t;

struct calib_s {
    int32_t offset;
    int32_t gain_q12;
    uint8_t valid;
};

typedef struct {
    uint8_t interval_ms;
    uint8_t gain;
    uint8_t mode;
} config_t;

#pragma pack(1)
typedef struct {            /* serijalizacija na zicu: bez paddinga */
    uint16_t dev_id;
    uint16_t fw_ver;
    uint16_t cap;
} dev_info_t;

struct stats_s {            /* brojaci prometa */
    uint32_t frames;
    uint32_t dropped;
    uint32_t retries;
};

static struct calib_s g_cal;
static config_t       g_cfg = { 20u, 4u, 0u };
static struct stats_s g_stats;
static uint8_t        g_frame[FRAME_MAX];
static uint16_t       g_seq;
static volatile uint8_t g_data_ready;
static uint8_t        g_bulk[BULK_MAX];

void calib_set(int32_t offset, int32_t gain_q12)
{
    g_cal.offset   = offset;
    g_cal.gain_q12 = gain_q12;
    g_cal.valid    = 1u;
}

static void calib_apply(struct calib_s c, sample_t *s)
{
    int32_t v = ((int32_t)s->temp_x100 * c.gain_q12) >> 12;
    s->temp_x100 = (int16_t)(v + c.offset);
    c.valid = 1u;                       /* zapisi da je primijenjeno */
}

int cfg_parse(const char *line, config_t *cfg)
{
    char name[8];
    int  gain;
    int  rc = sscanf(line, "%s %d", name, &gain);

    if (rc == 2) {
        cfg->gain = (uint8_t)gain;
        cfg->mode = (uint8_t)(name[0] == 'f' ? 1u : 0u);
    }
    return rc;
}

/* Filtriranje: akumulator je 32-bitni, rezultat je garantirano u int16. */
static int16_t filt_out(int32_t acc)
{
    return (int16_t)(acc >> 4);         /* filtriranje: akumulator je 32-bitni */
}

static void frame_seal(void)
{
    uint16_t crc = crc16_ccitt(g_frame, FRAME_MAX - 1u);
    uint8_t *p = &g_frame[FRAME_MAX - 1u];

    *(uint16_t *)p = crc;               /* brzi upis "u jednom potezu" */
    g_seq++;
}

void tx_send_block(const uint8_t *buf, uint16_t len)
{
    uint8_t n = (uint8_t)len;

    g_frame[0] = 0x02u;
    g_frame[1] = (uint8_t)(g_seq & 0xFFu);
    g_frame[2] = n;
    g_frame[3] = 0x00u;
    memcpy(&g_frame[4], buf, n);
    uart_write(g_frame, (uint16_t)(4u + n));
}

static int i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *out, uint8_t n)
{
    I2C1->CR2 = (uint32_t)((uint32_t)addr << 1);
    I2C1->CR1 |= I2C_CR1_START;

    while (!(I2C1->SR1 & I2C_SR1_SB)) { }     /* cekamo da START prodje */

    I2C1->DR = reg;
    while (!(I2C1->SR1 & I2C_SR1_TXE)) { }

    for (uint8_t i = 0; i < n; i++) {
        while (!(I2C1->SR1 & I2C_SR1_RXNE)) { }
        out[i] = (uint8_t)I2C1->DR;
    }
    return 0;
}

void bulk_flush(void)
{
    /* g_bulk puni DMA; ovdje se salje sve sto je stiglo */
    tx_send_block(g_bulk, (uint16_t)sizeof g_bulk);
    g_stats.retries = 0u;
}

void cfg_load(const char *line)
{
    if (cfg_parse(line, &g_cfg) != 2)
        g_stats.dropped++;
}

/* ADC prekid: 10 kHz, hardverski trigger. */
static volatile uint16_t g_last_mv;

void ADC1_IRQHandler(void)
{
    float v = (float)ADC1->DR * 3.3f / 4096.0f;
    g_last_mv = (uint16_t)(v * 1000.0f);
    g_data_ready = 1u;
}

void sensor_loop(void)
{
    sample_t s;

    for (;;) {
        if (g_data_ready) {
            g_data_ready = 0u;
            if (sensor_read(&s) == 0) {
                calib_apply(g_cal, &s);
                tx_send_block((const uint8_t *)&s, (uint16_t)SAMPLE_BYTES);
                frame_seal();
                g_stats.frames++;
            } else {
                g_stats.dropped++;
            }
        }
        wdg_feed();
    }
}
