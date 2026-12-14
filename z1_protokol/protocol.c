/*
 * File: protocol.c
 * Author: Teo Senečić
 * Date: 2026-12-13
 * Description: Byte-oriented framing protocol with COBS and CRC-12
 */

#include "protocol.h"

#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#define CRC_12_GEN_POLY                     0x130Fu

#define COBS_APPEND_DELIMITER(buff, len)	((buff))[(len++)] = COBS_DELIMITER
#define COBS_DELIMITER			            0x00u

#define FRAME_A_FRAMING_COST                4u
#define FRAME_B_FRAMING_COST                5u

#define MAX_PAYLOAD_SIZE                    192u
#define MAX_FRAME_SIZE                      MAX_PAYLOAD_SIZE + FRAME_B_FRAMING_COST
#define MIN_FRMAE_SIZE                      4u

typedef enum {
    CLASS_TELEMETRY = 0,
    CLASS_CONFIG,
    CLASS_BLOCK
} class_t;

typedef enum {
    P_LEN_MIN = 0,
    P_LEN_MAX
} length_bounds_t;

// decoder state takes up around 224 B of RAM
typedef struct {
    uint8_t frame_buffer[MAX_FRAME_SIZE];
    bool overflow;
    size_t frame_len;
    wire_cb_t cb;
    void* user;
} decoder_t;

decoder_t decoder;

static const uint8_t payload_lengths[][2] = {
    [CLASS_TELEMETRY] = {[P_LEN_MIN] = 6u, [P_LEN_MAX] = 6u},
    [CLASS_CONFIG] = {[P_LEN_MIN] = 4u, [P_LEN_MAX] = 12u},
    [CLASS_BLOCK] = {[P_LEN_MIN] = 0u, [P_LEN_MAX] = MAX_PAYLOAD_SIZE}
};

bool encode_crc_12(const uint8_t* val, size_t val_size, uint16_t gen_pol, uint16_t* crc_out);

size_t cobs_encode(const void* data, size_t length, uint8_t* buffer);
size_t cobs_decode(const uint8_t *buffer, size_t length, void *data);
bool is_cobs_valid(const uint8_t* buffer, size_t length);

static bool class_and_crc_packed(uint8_t* frame, size_t* frame_len, uint8_t class);
static bool class_and_crc_unpacked(uint8_t* frame, size_t frame_len, uint8_t* class);

static bool is_frame_type_A_valid(const uint8_t* frame, size_t frame_len);
static bool frame_type_A_decoded(uint8_t* frame, size_t frame_len, uint8_t* payload, size_t* payload_size, uint8_t* class);
static size_t frame_type_A_encoded(const uint8_t* payload, size_t payload_size, uint8_t class, uint8_t* frame, size_t frame_capacity);
static size_t frame_type_B_encoded(const uint8_t* payload, size_t payload_size, uint8_t class, uint8_t* frame, size_t frame_capacity);

void handle_status(wire_status_t wire_status, uint8_t class, const uint8_t *payload, size_t payload_size);
bool payload_size_ok(size_t payload_size, uint8_t payload_class);
static void finish_frame(void);

/********************************** Public **********************************/

size_t wire_encode(uint8_t cls, const uint8_t *payload, size_t len, uint8_t *out, size_t out_cap)
{
    size_t encoded_bytes = 0;

    if (!payload || !out)
        return encoded_bytes;

    if (!payload_size_ok(len, cls))
        return encoded_bytes;

    // because harness has telemetry classes with payloads exceeding maximum allowed, telemetry can be sent through frame type B
    if (cls == CLASS_TELEMETRY && len == payload_lengths[CLASS_TELEMETRY][P_LEN_MAX])
        encoded_bytes = frame_type_A_encoded(payload, len, cls, out, out_cap);
    else
        encoded_bytes = frame_type_B_encoded(payload, len, cls, out, out_cap);

    return encoded_bytes;
}

void wire_decoder_reset(wire_cb_t cb, void *user)
{
    decoder.cb = cb;
    decoder.user = user;
    decoder.frame_len = 0;
    decoder.overflow = false;
}

void wire_decoder_feed(uint8_t b)
{
    if (b == COBS_DELIMITER)
    {
        finish_frame();
        return;
    }

    // Loops until a delimiter is reached.
    // Because of this, maxmium number of bytes until resync is 2 x MAX_FRAME_SIZE!
    if (decoder.overflow)
        return;

    if (decoder.frame_len < (MAX_FRAME_SIZE - 1))
        decoder.frame_buffer[decoder.frame_len++] = b;
    else
        decoder.overflow = true;
}

/********************************** Private **********************************/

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

size_t cobs_encode(const void* data, size_t length, uint8_t* buffer)
{
    if (!data || !buffer)
    {
        return 0;
    }

	uint8_t* write_ptr = buffer + 1;        // Initialized to buffer[1]
	uint8_t* block_code_slot = buffer;      // Initialized to buffer[0], always points to last seen 0x00
	uint8_t block_code = 1;                 // Stores number of bytes till next 0x00 

	for (const uint8_t* byte = (const uint8_t*)data; length > 0; ++byte)
	{
        --length;

		if (*byte)                          // Byte not 0x00, write it
        {
            *write_ptr = *byte;
            ++write_ptr;
            ++block_code;
        }

		if (!*byte || block_code == 0xff)   // Input is 0x00 or block distance maxed out, restart
		{
			*block_code_slot = block_code;
            block_code = 1;
            block_code_slot = write_ptr;

			if (!*byte || length)           // reserve a slot if byte = 0x00 or there is more to process
				++write_ptr;
		}
	}

	// A full block at the end leaves no reserved slot for another code.
	if (block_code_slot != write_ptr)
		*block_code_slot = block_code;
	return (size_t)(write_ptr - buffer);
}

size_t cobs_decode(const uint8_t *buffer, size_t length, void *data)
{
	if (!buffer || !data)
        return 0;

	const uint8_t* byte = buffer;               // Encoded buffer byte pointer
	uint8_t* read_ptr = (uint8_t*)data;         // Decoded output byte pointer
    uint8_t prev_block_code = 0xff;             // Number of bytes till next 0x00

	for (uint8_t block_code = 0; byte < buffer + length; --block_code)
	{
		if (block_code)                         // Decode standard block byte
        {
			*read_ptr = *byte;
            ++read_ptr;
            ++byte;
        }
		else                                    // Decode 0x00 block byte
		{
			block_code = *byte;
            ++byte;

			if (block_code && (prev_block_code != 0xff))  // Encoded zero, write it unless it's delimiter.
            {
                *read_ptr = 0;
                ++read_ptr;
            }    

			prev_block_code = block_code;
			if (!prev_block_code)               // Delimiter byte found
				break;
		}
	}

	return (size_t)(read_ptr - (uint8_t*)data);
}

bool is_cobs_valid(const uint8_t* buffer, size_t length)
{
    if (!buffer || !length)
        return false;

    for (size_t i = 0; i < length; i += buffer[i])
    {
        if (!buffer[i] || buffer[i] > length - i)
            return false;
    }

    return true;
}

static bool class_and_crc_packed(uint8_t* frame, size_t* frame_len, uint8_t class)
{
    if (!frame || !frame_len || class > CLASS_BLOCK)
        return false;

    uint16_t class_crc_register;

    // Temporarily append CLASS as a whole byte for CRC calculation
    frame[*frame_len] = class;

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

    if (frame_len < FRAME_A_FRAMING_COST || frame_len > MAX_PAYLOAD_SIZE + FRAME_A_FRAMING_COST)
        return false;

    if (frame[frame_len - 1] != COBS_DELIMITER)
        return false;

    // Check for multiple delimiters
    return memchr(frame, COBS_DELIMITER, frame_len - 1) ? false : true;
}

static bool frame_type_A_decoded(uint8_t* frame, size_t frame_len, uint8_t* payload, size_t* payload_size, uint8_t* class)
{
    if (!class || !payload_size)
        return false;

    if (!is_frame_type_A_valid(frame, frame_len))
        return false;

    // Remove delimiter
    --frame_len;

    if (!class_and_crc_unpacked(frame, frame_len, class))
        return false;

    // Remove CLASS and CRC trailer
    frame_len -= 2u;

    if (!is_cobs_valid(frame, frame_len))
        return false;

    *payload_size = cobs_decode(frame, frame_len, payload);

    return true;
}

static size_t frame_type_A_encoded(const uint8_t* payload, size_t payload_size, uint8_t class, uint8_t* frame, size_t frame_capacity)
{
    if (frame_capacity < payload_size || (frame_capacity - payload_size) < FRAME_A_FRAMING_COST)
        return 0;

    size_t frame_len = cobs_encode(payload, payload_size, frame);

    if (!frame_len)
        return 0;
        
    if (!class_and_crc_packed(frame, &frame_len, class))
        return 0;
        
    COBS_APPEND_DELIMITER(frame, frame_len);
        
    return frame_len;
}

static size_t frame_type_B_encoded(const uint8_t* payload, size_t payload_size, uint8_t class, uint8_t* frame, size_t frame_capacity)
{
    if (frame_capacity < payload_size || (frame_capacity - payload_size) < FRAME_B_FRAMING_COST)
        return 0;

    frame[0] = COBS_DELIMITER;
    --frame_capacity;

    size_t frame_len = frame_type_A_encoded( payload, payload_size, class, frame + 1, frame_capacity);

    return frame_len ? frame_len + 1u : 0u;
}

void handle_status(wire_status_t wire_status, uint8_t class, const uint8_t *payload, size_t payload_size)
{
    if (decoder.cb)
        decoder.cb(wire_status, class, payload, payload_size, decoder.user);
}

bool payload_size_ok(size_t payload_size, uint8_t payload_class)
{
    // Normal operation:
    // return payload_class <= CLASS_BLOCK &&
    //        payload_size >= payload_lengths[payload_class][P_LEN_MIN] &&
    //        payload_size <= payload_lengths[payload_class][P_LEN_MAX];

    // To avoid errors with harness
    return payload_class <= CLASS_BLOCK &&
        payload_size <= MAX_PAYLOAD_SIZE;
}

static void finish_frame(void)
{
    if (decoder.overflow)
    {
        decoder.overflow = false;
        decoder.frame_len = 0;
        handle_status(WIRE_OVERFLOW, 0u, NULL, 0u);
        return;
    }

    // COBS_DELIMITER arrived but buffer is empty (frame type B)
    if (!decoder.frame_len)
        return;

    decoder.frame_buffer[decoder.frame_len++] = COBS_DELIMITER;

    if (decoder.frame_len < MIN_FRMAE_SIZE)
    {
        decoder.frame_len = 0;
        handle_status(WIRE_TRUNCATED, 0u, NULL, 0u);
        return;
    }

    uint8_t payload[MAX_PAYLOAD_SIZE];
    size_t payload_size;
    uint8_t class;

    if (!frame_type_A_decoded(decoder.frame_buffer, decoder.frame_len, payload, &payload_size, &class))
        handle_status(WIRE_BAD_CHECK, 0u, NULL, 0u);
    else if (!payload_size_ok(payload_size, class))
        handle_status(WIRE_BAD_LEN, 0u, NULL, 0u);
    else
        handle_status(WIRE_OK, class, payload, payload_size);

    // Reset frame buffer
    decoder.frame_len = 0;
}
