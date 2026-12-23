/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "png.h"

#include <emmintrin.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define PIXEL_BYTES 4
#define FILTER_UP 2
#define SYMBOL_COUNT 288
#define MATCH_MIN 3
#define MATCH_MAX 258
#define DISTANCE_CODE_4 3u
#define DISTANCE_BITS 5
#define ADLER_BASE 65521u
#define ADLER_RUN 5552u
#define ROW_ALIGN 16u
#define FIRST_CAPACITY 65536u
#define TAIL_BYTES 64u

/** @brief Growing output with a bit buffer for deflate codes. */
typedef struct Writer {
    uint8_t *data;
    size_t size;
    size_t capacity;
    uint64_t bits;
    int bitCount;
} Writer;

/** @brief Deflate code with its bits already reversed for output. */
typedef struct Code {
    uint16_t bits;
    uint16_t length;
} Code;

/**
 * @brief Makes room for more bytes.
 * @param writer Writer to grow.
 * @param extra Bytes that must fit.
 * @return false when memory ran out; the data so far stays valid.
 */
static bool writer_reserve(Writer *writer, size_t extra)
{
    size_t needed = writer->size + extra;
    if (needed <= writer->capacity) {
        return true;
    }
    size_t capacity = writer->capacity ? writer->capacity : FIRST_CAPACITY;
    while (capacity < needed) {
        capacity *= 2;
    }
    uint8_t *grown = realloc(writer->data, capacity);
    if (!grown) {
        return false;
    }
    writer->data = grown;
    writer->capacity = capacity;
    return true;
}

/**
 * @brief Appends bytes; the room must have been reserved.
 * @param writer Writer to extend.
 * @param bytes Bytes to append.
 * @param count Number of bytes.
 */
static void put_bytes(Writer *writer, const void *bytes, size_t count)
{
    memcpy(writer->data + writer->size, bytes, count);
    writer->size += count;
}

/**
 * @brief Writes a big-endian 32-bit value.
 * @param out Destination buffer.
 * @param value Value to write.
 */
static void store_u32(uint8_t *out, uint32_t value)
{
    out[0] = (uint8_t)(value >> 24);
    out[1] = (uint8_t)(value >> 16);
    out[2] = (uint8_t)(value >> 8);
    out[3] = (uint8_t)value;
}

/**
 * @brief Appends bits, lowest first; the room must have been reserved.
 * @param writer Writer to extend.
 * @param bits Bits to append.
 * @param count Number of bits, at most 32.
 */
static void put_bits(Writer *writer, uint32_t bits, int count)
{
    writer->bits |= (uint64_t)bits << writer->bitCount;
    writer->bitCount += count;
    while (writer->bitCount >= 8) {
        writer->data[writer->size++] = (uint8_t)writer->bits;
        writer->bits >>= 8;
        writer->bitCount -= 8;
    }
}

/**
 * @brief Gives the fixed deflate code of a literal or length symbol.
 * @param symbol Symbol, 0 to 287.
 * @return Code ready for put_bits.
 */
static Code fixed_code(uint32_t symbol)
{
    uint32_t value;
    int length;
    if (symbol < 144) {
        value = 0x30 + symbol;
        length = 8;
    } else if (symbol < 256) {
        value = 0x190 + symbol - 144;
        length = 9;
    } else if (symbol < 280) {
        value = symbol - 256;
        length = 7;
    } else {
        value = 0xC0 + symbol - 280;
        length = 8;
    }
    Code code = {0, (uint16_t)length};
    for (int i = 0; i < length; i++) {
        code.bits = (uint16_t)(code.bits << 1 | ((value >> i) & 1));
    }
    return code;
}

/**
 * @brief Appends a repetition of the previous pixel.
 * @param writer Writer to extend.
 * @param length Repeated bytes, MATCH_MIN to MATCH_MAX.
 * @param codes Codes of all symbols.
 */
static void put_match(Writer *writer, int length, const Code *codes)
{
    uint32_t rest = (uint32_t)(length - MATCH_MIN);
    uint32_t symbol = 257 + rest;
    int extra = 0;
    if (length == MATCH_MAX) {
        symbol = 285;
    } else if (rest >= 8) {
        while (rest >> (extra + 3)) {
            extra++;
        }
        symbol = 257 + ((uint32_t)extra << 2) + (rest >> extra);
    }
    put_bits(writer, codes[symbol].bits, codes[symbol].length);
    if (length != MATCH_MAX && extra > 0) {
        put_bits(writer, rest & ((1u << extra) - 1), extra);
    }
    uint32_t distance = 0;
    for (int i = 0; i < DISTANCE_BITS; i++) {
        distance = distance << 1 | ((DISTANCE_CODE_4 >> i) & 1);
    }
    put_bits(writer, distance, DISTANCE_BITS);
}

/**
 * @brief Counts how many bytes repeat the pixel before them.
 * @param row Filtered row.
 * @param from First byte to test, at least PIXEL_BYTES.
 * @param end Row length.
 * @return Length of the repetition, at most MATCH_MAX.
 */
static int repeat_length(const uint8_t *row, size_t from, size_t end)
{
    size_t limit = end - from < MATCH_MAX ? end - from : MATCH_MAX;
    size_t length = 0;
    while (length + 8 <= limit) {
        uint64_t here;
        uint64_t before;
        memcpy(&here, row + from + length, sizeof here);
        memcpy(&before, row + from + length - PIXEL_BYTES, sizeof before);
        if (here != before) {
            break;
        }
        length += 8;
    }
    while (length < limit && row[from + length] == row[from + length - PIXEL_BYTES]) {
        length++;
    }
    return (int)length;
}

/**
 * @brief Compresses one filtered row; the room must have been reserved.
 * @param writer Writer to extend.
 * @param row Filtered row with its filter byte.
 * @param length Row length in bytes.
 * @param codes Codes of all symbols.
 */
static void put_row(Writer *writer, const uint8_t *row, size_t length, const Code *codes)
{
    size_t at = 0;
    while (at < length) {
        int repeat = at >= PIXEL_BYTES ? repeat_length(row, at, length) : 0;
        if (repeat >= MATCH_MIN) {
            put_match(writer, repeat, codes);
            at += (size_t)repeat;
        } else {
            put_bits(writer, codes[row[at]].bits, codes[row[at]].length);
            at++;
        }
    }
}

/**
 * @brief Adds blocks of 16 bytes to the two Adler-32 sums, without reducing them.
 * @param a Sum of the bytes.
 * @param b Sum of the sums.
 * @param data Bytes to add.
 * @param length Multiple of 16, at most ADLER_RUN.
 */
static void adler_blocks(uint32_t *a, uint32_t *b, const uint8_t *data, size_t length)
{
    const __m128i zero = _mm_setzero_si128();
    const __m128i firstWeights = _mm_set_epi16(9, 10, 11, 12, 13, 14, 15, 16);
    const __m128i lastWeights = _mm_set_epi16(1, 2, 3, 4, 5, 6, 7, 8);
    __m128i sum = zero;
    __m128i earlier = zero;
    __m128i weighted = zero;
    for (size_t i = 0; i < length; i += 16) {
        __m128i bytes = _mm_loadu_si128((const __m128i *)(const void *)(data + i));
        earlier = _mm_add_epi32(earlier, sum);
        sum = _mm_add_epi32(sum, _mm_sad_epu8(bytes, zero));
        weighted = _mm_add_epi32(weighted, _mm_madd_epi16(_mm_unpacklo_epi8(bytes, zero), firstWeights));
        weighted = _mm_add_epi32(weighted, _mm_madd_epi16(_mm_unpackhi_epi8(bytes, zero), lastWeights));
    }
    __m128i total = _mm_add_epi32(_mm_slli_epi32(earlier, 4), weighted);
    uint32_t parts[4];
    _mm_storeu_si128((__m128i *)(void *)parts, total);
    *b += *a * (uint32_t)length + parts[0] + parts[1] + parts[2] + parts[3];
    _mm_storeu_si128((__m128i *)(void *)parts, sum);
    *a += parts[0] + parts[2];
}

/**
 * @brief Updates an Adler-32 checksum.
 * @param adler Running checksum, initially 1.
 * @param data Bytes to add.
 * @param length Number of bytes.
 * @return New checksum.
 */
static uint32_t adler32_update(uint32_t adler, const uint8_t *data, size_t length)
{
    uint32_t a = adler & 0xFFFF;
    uint32_t b = adler >> 16;
    while (length > 0) {
        size_t run = length < ADLER_RUN ? length : ADLER_RUN;
        size_t blocks = run / 16 * 16;
        adler_blocks(&a, &b, data, blocks);
        for (size_t i = blocks; i < run; i++) {
            a += data[i];
            b += a;
        }
        a %= ADLER_BASE;
        b %= ADLER_BASE;
        data += run;
        length -= run;
    }
    return b << 16 | a;
}

/**
 * @brief Computes the CRC-32 of a buffer.
 * @param data Bytes to check.
 * @param length Number of bytes.
 * @return Checksum.
 */
static uint32_t crc32_of(const uint8_t *data, size_t length)
{
    uint32_t table[4][256];
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t value = i;
        for (int bit = 0; bit < 8; bit++) {
            value = (value >> 1) ^ (0xEDB88320u & (0u - (value & 1u)));
        }
        table[0][i] = value;
    }
    for (int step = 1; step < 4; step++) {
        for (int i = 0; i < 256; i++) {
            uint32_t value = table[step - 1][i];
            table[step][i] = (value >> 8) ^ table[0][value & 0xFF];
        }
    }
    uint32_t crc = 0xFFFFFFFFu;
    size_t at = 0;
    for (; at + 4 <= length; at += 4) {
        uint32_t four;
        memcpy(&four, data + at, sizeof four);
        four ^= crc;
        crc = table[3][four & 0xFF] ^ table[2][(four >> 8) & 0xFF] ^ table[1][(four >> 16) & 0xFF] ^
              table[0][four >> 24];
    }
    for (; at < length; at++) {
        crc = (crc >> 8) ^ table[0][(crc ^ data[at]) & 0xFF];
    }
    return ~crc;
}

/**
 * @brief Starts a chunk whose length is not known yet; the room must have been reserved.
 * @param writer Writer to extend.
 * @param type Four-character chunk type.
 * @return Position to hand to chunk_end.
 */
static size_t chunk_begin(Writer *writer, const char *type)
{
    size_t start = writer->size;
    writer->size += 4;
    put_bytes(writer, type, 4);
    return start;
}

/**
 * @brief Fills in the length and appends the checksum; the room must have been reserved.
 * @param writer Writer to extend.
 * @param start Result of chunk_begin.
 */
static void chunk_end(Writer *writer, size_t start)
{
    uint8_t *chunk = writer->data + start;
    size_t payload = writer->size - start - 8;
    store_u32(chunk, (uint32_t)payload);
    store_u32(writer->data + writer->size, crc32_of(chunk + 4, payload + 4));
    writer->size += 4;
}

/**
 * @brief Subtracts the row above; the PNG filter "up".
 * @param filtered Receives the differences.
 * @param current Row to filter.
 * @param previous Row above.
 * @param length Number of bytes.
 */
static void filter_up(uint8_t *filtered, const uint8_t *current, const uint8_t *previous, size_t length)
{
    size_t i = 0;
    for (; i + 16 <= length; i += 16) {
        __m128i here = _mm_loadu_si128((const __m128i *)(const void *)(current + i));
        __m128i above = _mm_loadu_si128((const __m128i *)(const void *)(previous + i));
        _mm_storeu_si128((__m128i *)(void *)(filtered + i), _mm_sub_epi8(here, above));
    }
    for (; i < length; i++) {
        filtered[i] = (uint8_t)(current[i] - previous[i]);
    }
}

/**
 * @brief Compresses every row into the open data chunk.
 * @param writer Writer to extend.
 * @param rows Zeroed scratch for three rows: previous, current and filtered.
 * @param stride Distance between those rows in bytes.
 * @param rowBytes Row length including the filter byte.
 * @param height Number of rows.
 * @param source Row source.
 * @param user Pointer for the row source.
 * @return false when memory ran out.
 */
static bool put_image(Writer *writer, uint8_t *rows, size_t stride, size_t rowBytes, int height,
                      PngRowSource source, void *user)
{
    Code codes[SYMBOL_COUNT];
    for (uint32_t i = 0; i < SYMBOL_COUNT; i++) {
        codes[i] = fixed_code(i);
    }
    uint8_t *previous = rows;
    uint8_t *current = rows + stride;
    uint8_t *filtered = rows + 2 * stride;
    uint32_t adler = 1;
    put_bytes(writer, "\x78\x01", 2);
    put_bits(writer, 3, 3);
    filtered[0] = FILTER_UP;
    for (int y = 0; y < height; y++) {
        if (!writer_reserve(writer, rowBytes + rowBytes / 8 + TAIL_BYTES)) {
            return false;
        }
        source(user, y, current + 1);
        filter_up(filtered + 1, current + 1, previous + 1, rowBytes - 1);
        adler = adler32_update(adler, filtered, rowBytes);
        put_row(writer, filtered, rowBytes, codes);
        uint8_t *swap = previous;
        previous = current;
        current = swap;
    }
    put_bits(writer, 0, 7);
    put_bits(writer, 0, (8 - writer->bitCount) % 8);
    store_u32(writer->data + writer->size, adler);
    writer->size += 4;
    return true;
}

uint8_t *png_encode(int width, int height, PngRowSource source, void *user, size_t *size)
{
    size_t rowBytes = (size_t)width * PIXEL_BYTES + 1;
    size_t stride = (rowBytes + 2 * ROW_ALIGN - 1) / ROW_ALIGN * ROW_ALIGN;
    uint8_t *rows = calloc(3, stride);
    Writer writer = {0};
    if (!rows || !writer_reserve(&writer, FIRST_CAPACITY)) {
        free(rows);
        return NULL;
    }
    static const uint8_t FORMAT[5] = {8, 6, 0, 0, 0};
    uint8_t dimensions[8];
    store_u32(dimensions, (uint32_t)width);
    store_u32(dimensions + 4, (uint32_t)height);
    put_bytes(&writer, "\x89PNG\r\n\x1A\n", 8);
    size_t chunk = chunk_begin(&writer, "IHDR");
    put_bytes(&writer, dimensions, sizeof dimensions);
    put_bytes(&writer, FORMAT, sizeof FORMAT);
    chunk_end(&writer, chunk);
    chunk = chunk_begin(&writer, "IDAT");
    bool complete = put_image(&writer, rows + PIXEL_BYTES - 1, stride, rowBytes, height, source, user);
    free(rows);
    if (!complete) {
        free(writer.data);
        return NULL;
    }
    chunk_end(&writer, chunk);
    chunk_end(&writer, chunk_begin(&writer, "IEND"));
    *size = writer.size;
    return writer.data;
}
