#ifndef __WZ_CRC_H
#define __WZ_CRC_H

#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

static inline uint64_t bit_reverse(uint64_t val, int bits)
{
    uint64_t rev;
    int cnt;
    
    cnt = bits;
    rev = 0;
    val = val & ~((-1) << bits);
    
    while (val > 0) {
        
        rev <<= 1;
        rev |= val & 0x01;
        val >>= 1;
        cnt--;
    
    }
    
    rev <<= cnt;
    
    return rev;
}

static inline void crc_calc(size_t width, uint64_t poly, uint64_t init, uint64_t xorout, bool revin, bool revout, uint8_t *buf, size_t len, void *out, uint8_t *aux)
{
    size_t i, bit, nbits, dbits, temp;
    uint64_t mask, backup, crc = 0;
    
    /* Reverse Inputs. */
    if (revin) {
        for (i = 0; i < len; i++)
            aux[i] = bit_reverse(buf[i], 8);
        buf = aux;
    }
    
    /* Parameters initialize. */
    temp = width - 1;
    mask = 1 << temp;
    dbits = len << 3;
    nbits = dbits + width;
    
    /* Calculate CRC. */
    for (bit = 0; bit < nbits; bit ++) {
        
        backup = crc;
        crc <<= 1;
        if (bit < dbits)
            crc |= (buf[bit >> 3] >> (7 - (bit & 0x07))) & 0x01;
        if (bit == temp)
            crc ^= init;
        if (backup & mask)
            crc ^= poly;
    
    }
    
    /* Reverse Ouputs. */
    if (revout)
        crc = bit_reverse(crc, width);
    else
        crc &= ~((-1) << width);
    
    /* XOR Outputs. */
    crc ^= xorout;
    
    /* Copy Outputs to User Buffer. */
    memcpy(out, &crc, (width + 7) >> 3);
}

#endif
