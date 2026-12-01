// Fuzzes the SPU-ADPCM and CD-XA ADPCM decoders (PCSX::ADPCM::Decoder) over a byte stream.
// First byte selects the mode: bit0 XA vs SPU, bit1 8-bit XA, bit2 stereo XA.
#include <stddef.h>
#include <stdint.h>

#include "supportpsx/adpcm.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < 1) return -1;
    uint8_t mode = data[0];
    data++;
    size--;
    PCSX::ADPCM::Decoder dec;
    dec.reset();
    if (mode & 1) {
        unsigned bits = (mode & 2) ? 8 : 4;
        unsigned channels = (mode & 4) ? 2 : 1;
        int16_t out[224];
        for (size_t off = 0; off + 128 <= size; off += 128) dec.decodeXASoundGroup(data + off, out, bits, channels);
    } else {
        int16_t out[28];
        uint8_t flags;
        for (size_t off = 0; off + 16 <= size; off += 16) dec.decodeSPUBlock(data + off, out, &flags);
    }
    return 0;
}
