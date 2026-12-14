/* board.h — minimalni stubovi da se izvod iz projekta moze kompajlirati.
 * U stvarnom projektu ovo dolazi iz HAL-a; ovdje su samo deklaracije. */
#ifndef BOARD_H
#define BOARD_H
#include <stdint.h>
#include <stddef.h>

typedef struct { volatile uint32_t CR1, CR2, SR1, SR2, DR; } I2C_TypeDef;
typedef struct { volatile uint32_t DR, SR; } ADC_TypeDef;
extern I2C_TypeDef *const I2C1;
extern ADC_TypeDef *const ADC1;

#define I2C_CR1_START   (1u << 8)
#define I2C_SR1_SB      (1u << 0)
#define I2C_SR1_TXE     (1u << 7)
#define I2C_SR1_RXNE    (1u << 6)
#define I2C_SR1_AF      (1u << 10)

uint16_t crc16_ccitt(const uint8_t *d, size_t n);
void     uart_write(const uint8_t *buf, uint16_t len);
void     wdg_feed(void);
int      sensor_read(void *sample_out);   /* 0 = ok */
#endif
