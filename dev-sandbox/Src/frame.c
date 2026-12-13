#include "frame.h"
#include "cobs.h"
#include "crc.h"

#include <stdio.h>

#define FRAME_A_FRAMING_COST            4u
#define FRAME_B_FRAMING_COST            5u

#define ADD_FIXED_BITS(crc_register)    ((crc_register) = (uint16_t)(((crc_register) << 1) | 0x8001u))

enum length_bounds {
    P_LEN_MIN = 0,
    P_LEN_MAX
};

static uint8_t payload_lengths[][2] = {
    [CLASS_TELEMETRY] = {[P_LEN_MIN] = 6, [P_LEN_MAX] = 6},
    [CLASS_CONFIG] = {[P_LEN_MIN] = 4, [P_LEN_MAX] = 12},
    [CLASS_BLOCK] = {[P_LEN_MIN] = 0, [P_LEN_MAX] = 192}
};

static bool class_and_crc_packed(uint8_t* frame, size_t* frame_len, uint8_t class)
{
    if (!frame || !frame_len || class > CLASS_BLOCK)
        return false;

    uint16_t class_crc_register;

    // Temporarily append CLASS as a whole byte for CRC calculation
    frame[*frame_len] = class;

    // Calculate CRC over COBS-encoded payload + CLASS
    if (!encode_crc_12(frame, *frame_len + 1u, CRC_12_GEN_POLY, &class_crc_register))
        return false;

    // Pack CLASS into bits 13:12
    class_crc_register |= ((uint16_t)class) << 12;

    // Shift left and set both fixed bits
    class_crc_register = (class_crc_register << 1) | 0x8001u;

    // Overwrite temporary CLASS byte with the packed trailer
    frame[(*frame_len)++] = (uint8_t)(class_crc_register >> 8);
    frame[(*frame_len)++] = (uint8_t)class_crc_register;

    return true;
}

static bool class_and_crc_unpacked(uint8_t* frame, size_t frame_len, uint8_t* class)
{
    if (!frame || !class || !frame_len)
        return false;

    // Combine the last two bytes into a 16-bit register
    uint16_t class_crc_register = ((uint16_t)frame[frame_len - 2] << 8) | frame[frame_len - 1];

    // Verify both fixed bits
    if ((class_crc_register & 0x8001u) != 0x8001u)
        return false;

    // Remove the least significant fixed bit
    class_crc_register >>= 1;

    *class = (class_crc_register >> 12) & 0x03u;

    if (*class > CLASS_BLOCK)
        return false;

    uint16_t crc = class_crc_register & 0x0FFFu;

    // Reconstruct original CRC input
    frame[frame_len - 2] = *class;

    // Recalculate CRC over COBS-encoded payload + CLASS
    uint16_t calculated_crc;

    if (!encode_crc_12(frame, frame_len - 1u, CRC_12_GEN_POLY, &calculated_crc))
        return false;

    return calculated_crc == crc;
}

static bool is_frame_type_A_valid(const uint8_t* frame, size_t frame_len)
{
    if (!frame)
        return false;

    if (frame_len < FRAME_A_FRAMING_COST || frame_len > 254 + FRAME_A_FRAMING_COST)
        return false;

    if (frame[frame_len - 1] != COBS_DELIMITER)
        return false;

    // Check for unexpected delimiters
    if (memchr(frame, COBS_DELIMITER, frame_len - 1u))
        return false;

    return true;
}

static bool decode_frame_type_A(uint8_t* frame, size_t frame_len,
                                uint8_t* class, size_t* payload_size)
{
    if (!class || !payload_size)
        return false;

    if (!is_frame_type_A_valid(frame, frame_len))
        return false;

    // Remove delimiter
    --frame_len;

    // Unpack CLASS and verify CRC
    if (!class_and_crc_unpacked(frame, frame_len, class))
        return false;

    // Remove CLASS and CRC trailer
    frame_len -= 2u;

    *payload_size = cobs_decode(frame, frame_len, frame);

    return *payload_size == frame_len - 1u;
}

static bool encode_frame_type_A(uint8_t* payload, size_t payload_size, uint8_t class,
        uint8_t* frame, size_t frame_capcacity)
{
    if (!payload || !frame || !payload_size)
        return false;

    if ((frame_capcacity - payload_size) < FRAME_A_FRAMING_COST)
        return false;

    size_t frame_len = cobs_encode(payload, payload_size, frame);

    if (!frame_len)
        return false;
        
    if (!class_and_crc_packed(frame, &frame_len, class))
        return false;
        
    COBS_APPEND_DELIMITER(frame, frame_len);
        
    return true;
}

static bool encode_frame_type_B(uint8_t* payload, size_t payload_size, uint8_t* buffer, size_t buffer_size)
{
    printf("This type of frame is still not supported!\n");
    return false;
}

bool is_payload_length_ok(size_t payload_size, uint8_t payload_class)
{
    bool len_ok = true;

    switch (payload_class)
    {
        case CLASS_TELEMETRY:
            if ((payload_size < payload_lengths[CLASS_TELEMETRY][P_LEN_MIN]) ||
                (payload_size > payload_lengths[CLASS_TELEMETRY][P_LEN_MAX]))
                len_ok = false;
            break;

        case CLASS_CONFIG:
            if ((payload_size < payload_lengths[CLASS_CONFIG][P_LEN_MIN]) ||
                (payload_size > payload_lengths[CLASS_CONFIG][P_LEN_MAX]))
                len_ok = false;
            break;
            
        case CLASS_BLOCK:
            if ((payload_size < payload_lengths[CLASS_BLOCK][P_LEN_MIN]) ||
                (payload_size > payload_lengths[CLASS_BLOCK][P_LEN_MAX]))
                len_ok = false;
            break;

        default:
            break;
    }

    return len_ok;
}

bool encode_frame(uint8_t* payload, uint8_t payload_class, size_t payload_size, uint8_t* frame, size_t frame_capacity)
{
    bool encoded = false;

    switch (payload_class)
    {
        case CLASS_TELEMETRY:
            encoded = 
                is_payload_length_ok(payload_size, payload_class) && 
                encode_frame_type_A(payload, payload_size, payload_class, frame, frame_capacity);
            break;

        case CLASS_CONFIG:
            // encoded = 
            //     is_payload_length_ok(payload_size, payload_class) && 
            //     encode_frame_type_A(payload, payload_size, payload_class, frame, frame_capacity);
            break;

        case CLASS_BLOCK:
            // encoded = 
            //     is_payload_length_ok(payload_size, payload_class) && 
            //     encode_frame_type_A(payload, payload_size, payload_class, frame, frame_capacity);
            break;

        default:
            break;
    }

    return encoded;
}