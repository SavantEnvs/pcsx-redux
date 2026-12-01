// Fuzzes the MIDI file parser used by midi2psm/midi2spd (PCSX::MidiConverter::MidiFile::parse:
// MThd/MTrk chunks, VLQ deltas, running status, meta events), then the post-parse helpers the
// tools run on every file (loop-point search, metadata extraction).
#include <stddef.h>
#include <stdint.h>

#include <string>

#include "support/file.h"
#include "supportpsx/midi-converter.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    PCSX::IO<PCSX::File> file(new PCSX::BufferFile(const_cast<uint8_t*>(data), size));
    PCSX::MidiConverter::MidiFile midi;
    try {
        if (!midi.parse(file)) return 0;
        (void)PCSX::MidiConverter::findLoopPointTick(midi);
        std::string name, copyright;
        PCSX::MidiConverter::extractMidiMetadata(midi, name, copyright);
    } catch (...) {
    }
    return 0;
}
