#include "cobs.h"

#include <stdio.h>
#include <string.h>

#define MAX_FRAME_SIZE          254u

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

static void print_hex_val(uint8_t* val, size_t val_size)
{
    for (size_t i = 0; i < val_size; i++)
    {
        printf("%02x ", val[i]);
    }
}

bool test_cobs(uint8_t* payload_examples, size_t num_of_examples, size_t payload_size)
{
    size_t failed_tests = 0;

    for (size_t i = 0; i < num_of_examples; i++)
    {
        uint8_t* payload = &(payload_examples[i]);
        uint8_t buffer[MAX_FRAME_SIZE] = {0};
        uint8_t decoded_payload[payload_size];

        size_t buffer_encoded_len = cobs_encode(payload, payload_size, buffer);
        if (!buffer_encoded_len)
        {
            ++failed_tests;
            printf("FAIL [test %zu]: failed to encode!\n", i);
            continue;
        }

        buffer[buffer_encoded_len] = 0x00; // adding delimiter

        size_t buffer_decoded_len = cobs_decode(buffer, buffer_encoded_len + 1, decoded_payload);
        if (!buffer_decoded_len || buffer_decoded_len != payload_size)
        {
            ++failed_tests;
            printf("FAIL [test %zu]: failed to decode!\n", i);
            continue;
        }

        if (memcmp(decoded_payload, payload, payload_size) != 0 )
        {
            ++failed_tests;
            printf("FAIL [test %zu]: decoded_payload != payload!\n", i);
            continue;
        }

        printf("PASS [test %zu]:\n", i);
        printf("payload: ");
        print_hex_val(payload, payload_size);
        printf("\nencoded: ");
        print_hex_val(buffer, buffer_encoded_len + 1);
        printf("\n\n");
    }

    printf("** TEST REPORT: %zu/%zu tests passed [%s] **\n",
        num_of_examples - failed_tests,
        num_of_examples,
        failed_tests ? "FAIL" : "PASS"
    );

    return failed_tests == 0;
}
