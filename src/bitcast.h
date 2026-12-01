#pragma once
#include <stdint.h>
#include <string.h>

static inline float int_to_float_bits(uint32_t i) {
    float f;
    memcpy(&f, &i, sizeof(float));
    return f;
}

/* Packs 4 x 6-bit unsigned fields (0..63) into bits 0..23 of a u32 (exponent <= 1, 0% sNaN risk!) */
static inline float pack_u6x4_bits(int a, int b, int c, int d) {
    uint32_t u = ((uint32_t)(a & 0x3F))
               | (((uint32_t)(b & 0x3F)) << 6u)
               | (((uint32_t)(c & 0x3F)) << 12u)
               | (((uint32_t)(d & 0x3F)) << 18u);
    float f;
    memcpy(&f, &u, sizeof(float));
    return f;
}
