#include "board.h"
static I2C_TypeDef i2c1_inst;
I2C_TypeDef *const I2C1 = &i2c1_inst;
static ADC_TypeDef adc1_inst;
ADC_TypeDef *const ADC1 = &adc1_inst;
uint16_t crc16_ccitt(const uint8_t *d, size_t n){ (void)d; (void)n; return 0; }
void uart_write(const uint8_t *b, uint16_t l){ (void)b; (void)l; }
void wdg_feed(void){}
int sensor_read(void *s){ (void)s; return 0; }
