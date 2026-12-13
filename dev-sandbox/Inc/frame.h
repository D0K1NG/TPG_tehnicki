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

bool encode_frame(uint8_t* payload, uint8_t payload_class, size_t payload_size, uint8_t* buffer, size_t buffer_size);

#endif