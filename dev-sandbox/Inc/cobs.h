#ifndef COBS_H
#define COBS_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define COBS_APPEND_DELIMITER(buff, len)	((buff))[(len++)] = COBS_DELIMITER
#define COBS_FRAMING_COST(len) 				(2u + ((len) - 1u) / 254u)
#define COBS_DELIMITER						0x00u

/** COBS encode data to buffer
	@param data Pointer to input data to encode
	@param length Number of bytes to encode
	@param buffer Pointer to encoded output buffer
	@return Encoded buffer length in bytes
	@note Does not output with delimiter 0x00 byte
*/
size_t cobs_encode(const void* data, size_t length, uint8_t* buffer);

/** COBS encode data to buffer
	@param buffer Pointer to COBS encoded buffer
	@param length number of bytes in buffer
	@return True if COBS formating is correct
*/
bool is_cobs_valid(const uint8_t* buffer, size_t length);

/** COBS decode data from buffer
	@param buffer Pointer to encoded input bytes
	@param length Number of bytes to decode
	@param data Pointer to decoded output data
	@return Number of bytes successfully decoded
	@note Stops decoding if delimiter byte is found
*/
size_t cobs_decode(const uint8_t *buffer, size_t length, void *data);

/* Call COBS unit tests*/
bool test_cobs(uint8_t* payload_examples, size_t num_of_examples, size_t payload_size);

#endif
