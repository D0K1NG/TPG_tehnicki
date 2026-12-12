#include "frame.h"

#include <stdio.h>

#define FRAME_A_FRAP_LEN_MING_COST    4u
#define FRAME_B_FRAP_LEN_MING_COST    5u

enum length_bound {
    P_LEN_MIN = 0,
    P_LEN_MAX
};

static uint8_t payload_lengths[][2] = {
    [PAYLOAD_TELEMETRY] = {[P_LEN_MIN] = 6, [P_LEN_MAX] = 6},
    [PAYLOAD_CONFIG] = {[P_LEN_MIN] = 4, [P_LEN_MAX] = 12},
    [PAYLOAD_BLOCK] = {[P_LEN_MIN] = 0, [P_LEN_MAX] = 192}
};

static bool encode_frame_type_A(uint8_t* payload, size_t payload_size, uint8_t* buffer, size_t buffer_size)
{
    if (!payload || !buffer)
        return false;

    if (!payload_size || ((payload_size - buffer_size) < FRAME_A_FRAP_LEN_MING_COST))
        return false;

    return true;
}

static bool encode_frame_type_B(uint8_t* payload, size_t payload_size, uint8_t* buffer, size_t buffer_size)
{
    printf("This type of frame is still not supported!\n");
    return false;
}

bool encode_frame(uint8_t* payload, uint8_t payload_class, size_t payload_size, uint8_t* buffer, size_t buffer_size)
{
    bool pass = false;

    switch (payload_class)
    {
        case PAYLOAD_TELEMETRY:
            if ((payload_size < payload_lengths[PAYLOAD_TELEMETRY][P_LEN_MIN]) ||
                (payload_size > payload_lengths[PAYLOAD_TELEMETRY][P_LEN_MAX]))
                return false;
            pass = encode_frame_type_A(payload, payload_size, buffer, buffer_size);
            break;

        case PAYLOAD_CONFIG:
            if ((payload_size < payload_lengths[PAYLOAD_CONFIG][P_LEN_MIN]) ||
                (payload_size > payload_lengths[PAYLOAD_CONFIG][P_LEN_MAX]))
                return false;
            pass = encode_frame_type_B(payload, payload_size, buffer, buffer_size);
            break;

        case PAYLOAD_BLOCK:
            if ((payload_size < payload_lengths[PAYLOAD_BLOCK][P_LEN_MIN]) ||
                (payload_size > payload_lengths[PAYLOAD_BLOCK][P_LEN_MAX]))
                return false;
            pass = encode_frame_type_B(payload, payload_size, buffer, buffer_size);
            break;

        default:
            break;
    }

    return pass;
}