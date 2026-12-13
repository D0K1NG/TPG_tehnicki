#ifndef FRAME_H
#define FRAME_H

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>

enum frame_class {
    CLASS_TELEMETRY = 0,
    CLASS_CONFIG,
    CLASS_BLOCK
};

typedef enum {
    WIRE_OK = 0,        /* okvir primljen i provjera ispravna */
    WIRE_BAD_CHECK,     /* okvir kompletiran, provjera ne prolazi */
    WIRE_BAD_LEN,       /* duljina izvan dopustenih granica za klasu */
    WIRE_TRUNCATED,     /* okvir prekinut prije kraja */
    WIRE_OVERFLOW       /* okvir veci od internog buffera */
} wire_status_t;

typedef void (*wire_cb_t)(wire_status_t status, uint8_t cls,  const uint8_t *payload, size_t len, void *user);

size_t encode_frame(uint8_t* payload, size_t payload_size, uint8_t payload_class, uint8_t* frame, size_t frame_capacity);

void decode_byte_stream(uint8_t byte);

void decoder_reset(wire_cb_t cb, void *user);

#endif