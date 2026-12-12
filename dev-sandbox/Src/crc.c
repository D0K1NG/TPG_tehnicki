#include "crc.h"

#include <stdio.h>
#include <string.h>

#define ARRAY_SIZE(array) (sizeof(array) / sizeof((array)[0]))

bool encode_crc_12(const uint8_t* val, size_t val_size, uint16_t gen_pol, uint16_t* crc_out)
{
    if (!val || !val_size || !crc_out)
        return false;

    uint16_t crc = 0;
    for (size_t i = 0; i < val_size; i++)
    {
        crc ^= ((uint16_t)val[i]) << 4;
        for (int j = 0; j < 8; j++)
        {
            crc <<= 1;
            if (crc & 0x1000u)
                crc ^= gen_pol;
        }
    }

    *crc_out = crc;
    return true;
}

bool is_crc_good(const uint8_t* val, size_t val_size, uint16_t gen_pol)
{
    if (!val || !val_size)
        return false;

    uint16_t remainder;
    return encode_crc_12(val, val_size, gen_pol, &remainder) && remainder == 0;
}


/*****************************  CRC tests  *************************/

enum {
    FRAME_BYTES = 256,
    FRAME_BITS = FRAME_BYTES * 8,
    DATA_BYTES = FRAME_BYTES - 2,
    MAX_BURST_BITS = 8,
};

/* Bit zero is the first transmitted bit, at the MSB of the first byte. */
struct error_sample {
    size_t count;
    size_t bits[MAX_BURST_BITS];
};

static const struct error_sample one_bit_errors[] = {
    {1, {0}}, {1, {7}}, {1, {8}}, {1, {31}}, {1, {255}},
    {1, {1024}}, {1, {DATA_BYTES * 8 - 1}}, {1, {DATA_BYTES * 8}},
    {1, {FRAME_BITS - 5}}, {1, {FRAME_BITS - 1}},
};

static const struct error_sample two_bit_errors[] = {
    {2, {0, 1}}, {2, {0, 7}}, {2, {7, 8}}, {2, {9, 25}},
    {2, {64, 319}}, {2, {0, 1024}}, {2, {0, DATA_BYTES * 8 - 1}},
    {2, {DATA_BYTES * 8 - 1, DATA_BYTES * 8}},
    {2, {0, FRAME_BITS - 2}}, {2, {0, FRAME_BITS - 1}},
};

/* Spans are measured from the first through the last flipped bit. */
static const struct error_sample burst_errors[] = {
    {3, {0, 1, 2}},
    {3, {6, 8, 9}},
    {3, {15, 17, 19}},
    {4, {30, 31, 33, 35}},
    {3, {254, 256, 260}},
    {8, {512, 513, 514, 515, 516, 517, 518, 519}},
    {4, {1021, 1022, 1025, 1028}},
    {4, {2028, 2031, 2032, 2035}},
    {3, {2036, 2039, 2043}},
    {5, {2040, 2041, 2043, 2045, 2047}},
};

static bool test_errors(const char *label, const uint8_t frame[FRAME_BYTES],
                        const struct error_sample *samples, size_t count)
{
    uint8_t damaged[FRAME_BYTES];
    size_t detected = 0;

    for (size_t i = 0; i < count; i++)
    {
        memcpy(damaged, frame, sizeof(damaged));
        for (size_t j = 0; j < samples[i].count; j++)
        {
            const size_t bit = samples[i].bits[j];
            damaged[bit / 8] ^= (uint8_t)(0x80u >> (bit % 8)); // first bit is MSB
        }

        if (is_crc_good(damaged, sizeof(damaged), CRC_12_GEN_POLY))
            printf("%s: sample %zu undetected\n", label, i + 1);
        else
            detected++;
    }

    printf("%s: %zu/%zu detected\n", label, detected, count);
    return detected == count;
}

static bool test_reference_error()
{
    /* CRC-12 with initial value zero over the ASCII bytes for 123456789. */
    static const uint8_t reference[] = { 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39 };
    uint16_t reference_crc;

    bool reference_pass = encode_crc_12(reference, sizeof reference, CRC_12_GEN_POLY, &reference_crc) &&
        reference_crc == 0xD67u;

    printf("CRC-12 reference vector: %s\n", reference_pass ? "PASS" : "FAIL");

    return reference_pass;
}

bool test_crc(const uint8_t* payload, size_t payload_size)
{
    bool reference_pass = test_reference_error();

    uint8_t frame[FRAME_BYTES];
    uint8_t payload_bytes[payload_size];

    memcpy(payload_bytes, payload, sizeof payload_bytes);
    
    for (size_t i = 0; i < DATA_BYTES; i++)
        frame[i] = payload_bytes[i % sizeof payload_bytes];

    uint16_t crc;
    if (!encode_crc_12(frame, DATA_BYTES, CRC_12_GEN_POLY, &crc))
    {
        puts("Clean frame: FAIL (could not encode payload)");
        return false;
    }

    /* Append the 12-bit CRC followed by four zero bits for byte alignment. */
    frame[DATA_BYTES] = (uint8_t)(crc >> 4);
    frame[DATA_BYTES + 1] = (uint8_t)(crc << 4);

    if (!is_crc_good(frame, sizeof frame, CRC_12_GEN_POLY))
    {
        puts("Clean frame: FAIL (CRC rejected)");
        return false;
    }
    printf("Clean %zu-byte frame: PASS\n", sizeof frame);

    bool one_bit_pass = test_errors("Single-bit errors", frame, one_bit_errors, ARRAY_SIZE(one_bit_errors));
    bool two_bit_pass = test_errors("Two-bit errors", frame, two_bit_errors, ARRAY_SIZE(two_bit_errors));
    bool burst_pass = test_errors("Burst errors (up to 8 bits)", frame, burst_errors, ARRAY_SIZE(burst_errors));
    
    return reference_pass && one_bit_pass && two_bit_pass && burst_pass;
}
