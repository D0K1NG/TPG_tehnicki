#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "crc.h"
#include "cobs.h"
#include "frame.h"

#define ARRAY_SIZE(x) sizeof(x)/sizeof(x[0])

#define TELEMETRY_PAYLOAD_SIZE  6u
#define MAX_FRAME_SIZE          256u

static enum telemetry_type {
    TELEMETRY_ALL_ZEROS = 0,
    TELEMETRY_ALL_ONES,
    TELEMETRY_MIXED1,
    TELEMETRY_MIXED2,
    TELEMETRY_NUMBER_OF_EXAMPLES
};

static uint8_t telemetry_examples[][TELEMETRY_PAYLOAD_SIZE] = {
    [TELEMETRY_ALL_ZEROS] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },
    [TELEMETRY_ALL_ONES] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
    [TELEMETRY_MIXED1] = { 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF },
    [TELEMETRY_MIXED2] = { 0xFF, 0xF0, 0x05, 0x00, 0x08, 0x00 }
};

int int_to_binary_str(uint8_t* val, size_t val_size, char *out, size_t out_len)
{
    if (!val || !out)
        return -1;

    if (!out_len || val_size > (out_len-1)/8)
        return -1;

    for (size_t i = 0; i < val_size; i++)
    {
        uint8_t shift_register = val[val_size-1-i];
        for (int j = 0; j < 8; j++)
        {
            out[i*8+j] = (shift_register & 0x80) ? '1' : '0';
            shift_register <<= 1;
        }
    }

    out[val_size * 8] = '\0';
    return 0;
}

int print_hex_val(uint8_t* val, size_t val_size)
{
    for (int i = 0; i < val_size; i++)
    {
        printf("%02x ", val[i]);
    }
}

void reverse_array(uint8_t* arr, size_t size)
{
    if (!arr || size < 2)
        return;

    uint8_t *left = arr;
    uint8_t *right = arr+size-1;
    uint8_t tmp;

    while (left < right)
    {
        if (*right == '\0')
        {
            ++left;
            --right;    
            continue;
        }

        tmp = *left;
        *left = *right;
        *right = tmp;

        ++left;
        --right;
    }
}

int main(void)
{
    printf("******\tCRC test START\t******\n");
    test_crc(telemetry_examples[TELEMETRY_MIXED2], TELEMETRY_PAYLOAD_SIZE);
    printf("******\t CRC test END \t******\n\n");

    printf("******\tCOBS test START\t******\n");
    test_cobs(telemetry_examples, TELEMETRY_NUMBER_OF_EXAMPLES, TELEMETRY_PAYLOAD_SIZE);
    printf("******\t COBS test END \t******\n\n");

    return 0;
}
