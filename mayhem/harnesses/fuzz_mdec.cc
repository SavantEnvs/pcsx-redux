// Fuzzes the MDEC run-level decoder (PCSX::MDECDecoder::decodeFrame: macroblock decode, IDCT,
// colour conversion), the code the emulator's MDEC and tools/mdec decode through.
// Input layout: 64B Y quant table, 64B UV quant table, 1 byte flags (bit0 column-major,
// bit1 standard tables instead of the uploaded ones, bit2 custom scale), 1 byte width/16-1
// (mod 20), 1 byte height/16-1 (mod 15), then the little-endian halfword stream.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <vector>

#include "core/mdec-decoder.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < 131) return -1;
    PCSX::MDECDecoder::Tables tables;
    uint8_t flags = data[128];
    tables.setStandard();
    if (!(flags & 2)) tables.setQuant(data, data + 64);
    if (flags & 4) {
        int16_t scale[64];
        for (int i = 0; i < 64; i++) scale[i] = int16_t(data[i] * 37 - data[64 + i]);
        tables.setScale(scale);
    }
    unsigned width = (data[129] % 20 + 1) * 16;
    unsigned height = (data[130] % 15 + 1) * 16;
    size_t words = (size - 131) / 2;
    std::vector<uint16_t> rl(words + 1);
    memcpy(rl.data(), data + 131, words * 2);
    std::vector<uint8_t> rgb(width * height * 3);
    PCSX::MDECDecoder::decodeFrame(rl.data(), unsigned(words), tables, width, height, flags & 1, rgb.data());
    // The single-macroblock entry points, as the emulator's MDEC drives them.
    int blk[PCSX::MDECDecoder::BLOCKS * PCSX::MDECDecoder::DSIZE2];
    PCSX::MDECDecoder::Status st;
    const uint16_t* end = rl.data() + words;
    const uint16_t* p = PCSX::MDECDecoder::decodeMacroblock(blk, rl.data(), tables, end, &st);
    (void)p;
    uint8_t img24[16 * 16 * 3];
    uint16_t img15[16 * 16];
    PCSX::MDECDecoder::toRGB24(blk, img24, flags & 8);
    PCSX::MDECDecoder::toRGB15(blk, img15, flags & 8, flags & 16);
    return 0;
}
