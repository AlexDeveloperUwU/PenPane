/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/png.h"

/**
 * @brief Reads a big-endian 32-bit value.
 * @param bytes Four bytes.
 * @return Decoded value.
 */
static uint32_t read_u32(const uint8_t *bytes)
{
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) | ((uint32_t)bytes[2] << 8) | bytes[3];
}

/**
 * @brief Computes a CRC-32 independently of the encoder.
 * @param data Bytes to checksum.
 * @param length Number of bytes.
 * @return Standard CRC-32 as used by PNG.
 */
static uint32_t reference_crc(const uint8_t *data, size_t length)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < length; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

/** @brief Compressed data being read bit by bit. */
typedef struct Reader {
    const uint8_t *data;
    size_t size;
    size_t bit;
} Reader;

/**
 * @brief Reads bits, lowest first.
 * @param reader Data to read.
 * @param count Number of bits.
 * @return Value of the bits.
 */
static uint32_t read_bits(Reader *reader, int count)
{
    uint32_t value = 0;
    for (int i = 0; i < count; i++) {
        assert(reader->bit / 8 < reader->size);
        value |= (uint32_t)((reader->data[reader->bit / 8] >> (reader->bit % 8)) & 1) << i;
        reader->bit++;
    }
    return value;
}

/**
 * @brief Reads one literal or length symbol of the fixed deflate code (RFC 1951, 3.2.6).
 * @param reader Data to read.
 * @return Symbol, 0 to 287.
 */
static uint32_t read_symbol(Reader *reader)
{
    uint32_t code = 0;
    for (int length = 1; length <= 9; length++) {
        code = code << 1 | read_bits(reader, 1);
        if (length == 7 && code <= 0x17)
            return 256 + code;
        if (length == 8 && code >= 0x30 && code <= 0xBF)
            return code - 0x30;
        if (length == 8 && code >= 0xC0 && code <= 0xC7)
            return 280 + code - 0xC0;
        if (length == 9 && code >= 0x190)
            return 144 + code - 0x190;
    }
    assert(!"invalid code");
    return 0;
}

/**
 * @brief Inflates one zlib stream made of a fixed-code block and verifies its Adler-32.
 * @param data Stream.
 * @param size Stream length.
 * @param out Receives the bytes.
 * @param capacity Room in out.
 * @return Number of bytes written.
 */
static size_t inflate_fixed(const uint8_t *data, size_t size, uint8_t *out, size_t capacity)
{
    static const int LENGTH_BASE[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                        31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    assert(size > 6 && data[0] == 0x78 && (data[0] * 256 + data[1]) % 31 == 0);
    Reader reader = {data, size, 16};
    assert(read_bits(&reader, 1) == 1 && read_bits(&reader, 2) == 1);
    size_t count = 0;
    uint32_t symbol;
    while ((symbol = read_symbol(&reader)) != 256) {
        if (symbol < 256) {
            assert(count < capacity);
            out[count++] = (uint8_t)symbol;
            continue;
        }
        assert(symbol <= 285);
        int extra = symbol < 265 || symbol == 285 ? 0 : (int)(symbol - 261) / 4;
        size_t length = (size_t)LENGTH_BASE[symbol - 257] + read_bits(&reader, extra);
        uint32_t distanceCode = 0;
        for (int i = 0; i < 5; i++) {
            distanceCode = distanceCode << 1 | read_bits(&reader, 1);
        }
        assert(distanceCode < 4);
        size_t distance = distanceCode + 1;
        assert(distance <= count && count + length <= capacity);
        for (size_t i = 0; i < length; i++, count++) {
            out[count] = out[count - distance];
        }
    }
    size_t end = (reader.bit + 7) / 8;
    assert(end + 4 == size);
    uint32_t a = 1;
    uint32_t b = 0;
    for (size_t i = 0; i < count; i++) {
        a = (a + out[i]) % 65521;
        b = (b + a) % 65521;
    }
    assert(read_u32(data + end) == (b << 16 | a));
    return count;
}

/** @brief Image handed to the encoder row by row. */
typedef struct Image {
    const uint8_t *rgba;
    size_t rowBytes;
    int nextRow;
} Image;

/**
 * @brief Row source that also checks the order in which rows are asked for.
 * @param user Image to read.
 * @param y Row index.
 * @param rgba Receives the row.
 */
static void image_row(void *user, int y, uint8_t *rgba)
{
    Image *image = user;
    assert(y == image->nextRow++);
    assert((uintptr_t)rgba % 4 == 0);
    memcpy(rgba, image->rgba + (size_t)y * image->rowBytes, image->rowBytes);
}

/**
 * @brief Encodes an image, walks every chunk, verifies its CRC and recovers the pixel rows.
 * @param width Image width.
 * @param height Image height.
 * @param run Bytes that share one value; 1 gives noise, larger values give flat areas.
 * @return Size of the PNG.
 */
static size_t round_trip(int width, int height, size_t run)
{
    size_t rowBytes = (size_t)width * 4;
    uint8_t *rgba = malloc(rowBytes * (size_t)height);
    assert(rgba);
    for (size_t i = 0; i < rowBytes * (size_t)height; i++) {
        rgba[i] = (uint8_t)(i / run * 7 + i / run / 251);
    }
    Image image = {rgba, rowBytes, 0};
    size_t size = 0;
    uint8_t *png = png_encode(width, height, image_row, &image, &size);
    assert(png);
    static const uint8_t SIGNATURE[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    assert(size > 8 && memcmp(png, SIGNATURE, 8) == 0);

    uint8_t *inflated = malloc(rowBytes * (size_t)height + (size_t)height + 16);
    assert(inflated);
    size_t inflatedSize = 0;
    bool sawHeader = false;
    bool sawEnd = false;
    size_t at = 8;
    while (at < size) {
        uint32_t length = read_u32(png + at);
        const uint8_t *type = png + at + 4;
        const uint8_t *data = png + at + 8;
        assert(at + 12 + length <= size);
        assert(read_u32(data + length) == reference_crc(type, length + 4));
        if (memcmp(type, "IHDR", 4) == 0) {
            assert(length == 13 && read_u32(data) == (uint32_t)width &&
                   read_u32(data + 4) == (uint32_t)height);
            assert(data[8] == 8 && data[9] == 6);
            sawHeader = true;
        } else if (memcmp(type, "IDAT", 4) == 0) {
            inflatedSize = inflate_fixed(data, length, inflated, (rowBytes + 1) * (size_t)height);
        } else if (memcmp(type, "IEND", 4) == 0) {
            assert(length == 0);
            sawEnd = true;
        }
        at += 12 + length;
    }
    assert(sawHeader && sawEnd && at == size);
    assert(inflatedSize == (rowBytes + 1) * (size_t)height);
    for (int y = 0; y < height; y++) {
        uint8_t *row = inflated + (size_t)y * (rowBytes + 1);
        assert(row[0] == 2);
        const uint8_t *above = y > 0 ? row - rowBytes - 1 : NULL;
        for (size_t i = 1; above && i <= rowBytes; i++) {
            row[i] = (uint8_t)(row[i] + above[i]);
        }
        assert(memcmp(row + 1, rgba + (size_t)y * rowBytes, rowBytes) == 0);
    }
    free(inflated);
    free(png);
    free(rgba);
    return size;
}

int main(void)
{
    round_trip(1, 1, 1);
    round_trip(3, 2, 1);
    round_trip(17, 1200, 1);
    size_t noise = round_trip(200, 100, 1);
    assert(noise < (size_t)200 * 100 * 4 * 9 / 8 + 1024);
    for (size_t run = 2; run <= 2100; run += run < 300 ? 1 : 97) {
        round_trip(131, 9, run);
    }
    assert(round_trip(1000, 500, (size_t)1000 * 500 * 4) < 20000);
    printf("png tests passed\n");
    return 0;
}
