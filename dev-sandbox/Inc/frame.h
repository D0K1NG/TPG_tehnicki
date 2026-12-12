#ifndef FRAME_H
#define FRAME_H

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>

enum payload_class {
    PAYLOAD_TELEMETRY = 0,
    PAYLOAD_CONFIG,
    PAYLOAD_BLOCK
};

bool encode_frame(uint8_t* payload, uint8_t payload_class, size_t payload_size, uint8_t* buffer, size_t buffer_size);

#endif