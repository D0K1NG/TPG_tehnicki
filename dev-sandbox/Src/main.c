#include "crc.h"
#include "cobs.h"
#include "frame.h"

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define ARRAY_SIZE(x) sizeof(x)/sizeof(x[0])

#define TELEMETRY_PAYLOAD_SIZE  6u
#define MAX_FRAME_SIZE          256u

enum telemetry_type {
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

typedef struct {
    const uint8_t *expected_payload;
    unsigned callbacks;
    bool matches;
} telemetry_delivery_t;

static void check_telemetry(wire_status_t status, uint8_t cls,
                            const uint8_t *payload, size_t len, void *user)
{
    telemetry_delivery_t *delivery = user;
    ++delivery->callbacks;
    delivery->matches = status == WIRE_OK && cls == CLASS_TELEMETRY &&
                        payload && len == TELEMETRY_PAYLOAD_SIZE &&
                        memcmp(payload, delivery->expected_payload, len) == 0;
}

static bool telemetry_delivered(const uint8_t *frame, size_t frame_len,
                                const uint8_t *expected_payload)
{
    telemetry_delivery_t delivery = { .expected_payload = expected_payload };
    decoder_reset(check_telemetry, &delivery);

    for (size_t i = 0; i + 1 < frame_len; ++i)
        decode_byte_stream(frame[i]);

    bool arrived_early = delivery.callbacks != 0;
    decode_byte_stream(frame[frame_len - 1]);
    decoder_reset(NULL, NULL);

    return !arrived_early && delivery.callbacks == 1 && delivery.matches;
}

int main(void)
{
    // printf("******\tCRC test START\t******\n");
    // test_crc(telemetry_examples[TELEMETRY_MIXED2], TELEMETRY_PAYLOAD_SIZE);
    // printf("******\t CRC test END \t******\n\n");

    // printf("******\tCOBS test START\t******\n");
    // test_cobs(telemetry_examples, TELEMETRY_NUMBER_OF_EXAMPLES, TELEMETRY_PAYLOAD_SIZE);
    // printf("******\t COBS test END \t******\n\n");

    const uint8_t known_frame[] = {
        0x04, 0xFF, 0xF0, 0x05, 0x02, 0x08, 0x01, 0x85, 0xE7, 0x00
    };
    uint8_t frame[sizeof known_frame] = {0};
    uint8_t *sample = telemetry_examples[TELEMETRY_MIXED2];

    bool receive_ok = telemetry_delivered(known_frame, sizeof known_frame, sample);
    puts(receive_ok ? "Telemetry fixture: PASS" : "Telemetry fixture: FAIL");

    size_t frame_len = encode_frame(sample, TELEMETRY_PAYLOAD_SIZE, CLASS_TELEMETRY,
                                    frame, sizeof frame);
    if (frame_len == 0)
    {
        puts("Telemetry round trip: FAIL (encode)");
        return EXIT_FAILURE;
    }

    bool round_trip_ok = telemetry_delivered(frame, frame_len, sample);
    puts(round_trip_ok ? "Telemetry round trip: PASS"
                       : "Telemetry round trip: FAIL (delivery)");
    return receive_ok && round_trip_ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
