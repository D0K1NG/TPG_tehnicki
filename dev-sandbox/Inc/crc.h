#ifndef CRC_H
#define CRC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CRC_12_GEN_POLY 0x130Fu

/** Encode value with CRC-12
    @param val Pointer to value you want to encode
    @param val_size Length of the value you want to encode
    @param gen_pol Generator polynomial value
    @param crc_out Pointer to register where CRC will be stored 
    @return Returns true if succesful
*/

bool encode_crc_12(const uint8_t *val, size_t val_size, uint16_t gen_pol, uint16_t *crc_out);

/** Decode value containing a CRC-12
    @param val Pointer to value you want to decode
    @param val_size Length of the value you want to decode
    @param gen_pol Generator polynomial value
    @return Returns true if succesfu
*/
bool is_crc_good(const uint8_t *val, size_t val_size, uint16_t gen_pol);


/* Call CRC unit tests */
bool test_crc(const uint8_t* payload, size_t payload_size);

#endif
