// Fuzzes tools/midi2spd end to end: the MIDI parser, TinySoundFont's SF2/SF3 loader
// (tsf_load_memory), the region lookup / sample extraction / ADPCM encoding of the stream generator,
// and the split .spd/.smp writers. Driven exactly like the CLI:
//   midi2spd <in.mid> -s <in.sf2> -o <out.spd> -i <out.smp>
// Input layout: a little-endian uint32 N, then N bytes of MIDI file, then the SoundFont bank
// (N is clamped to what is there).
#include <string.h>

#include "tool_driver.h"

extern int midi2spd_main(int argc, char** argv);

static std::string g_dir;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    g_dir = mayhem::scratchDir("midi2spd");
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (g_dir.empty() || size < 4) return 0;
    uint32_t n;
    memcpy(&n, data, 4);
    data += 4;
    size -= 4;
    size_t midiSize = n < size ? n : size;
    std::string mid = g_dir + "/in.mid", sf2 = g_dir + "/in.sf2", spd = g_dir + "/out.spd", smp = g_dir + "/out.smp";
    if (!mayhem::writeFile(mid, data, midiSize) || !mayhem::writeFile(sf2, data + midiSize, size - midiSize)) return 0;
    mayhem::runTool(midi2spd_main, {"midi2spd", mid, "-s", sf2, "-o", spd, "-i", smp});
    unlink(spd.c_str());
    unlink(smp.c_str());
    return 0;
}
