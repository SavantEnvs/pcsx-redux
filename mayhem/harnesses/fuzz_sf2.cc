// Fuzzes the SoundFont 2/3 reader (PCSX::SF2::read, incl. stb_vorbis decode of SF3 samples) and
// the comment-record parser (SF2::readComment -> SPUSample::records).
#include <stddef.h>
#include <stdint.h>

#include <string>

#include "supportpsx/sf2.h"
#include "supportpsx/spusample.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    try {
        auto samples = PCSX::SF2::read(data, size);
        (void)samples;
    } catch (...) {
    }
    try {
        std::string comment = PCSX::SF2::readComment(data, size);
        auto recs = PCSX::SPUSample::records(comment);
        (void)recs;
    } catch (...) {
    }
    return 0;
}
