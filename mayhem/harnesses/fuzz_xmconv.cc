// Fuzzes tools/xmconv end to end: the FastTracker 2 XM loader and the ProTracker-family MOD loader
// it dispatches to (modChannels), then the channel packing, ADPCM encoding and SPU layout of the
// samples, and the .xmp/.smp writers. Driven exactly like the CLI:
//   xmconv <in.xm> -o <out.xmp> -s <out.smp>
#include "tool_driver.h"

extern int xmconv_main(int argc, char** argv);

static std::string g_dir;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    g_dir = mayhem::scratchDir("xmconv");
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (g_dir.empty()) return 0;
    std::string in = g_dir + "/in.xm", xmp = g_dir + "/out.xmp", smp = g_dir + "/out.smp";
    if (!mayhem::writeFile(in, data, size)) return 0;
    mayhem::runTool(xmconv_main, {"xmconv", in, "-o", xmp, "-s", smp});
    unlink(xmp.c_str());
    unlink(smp.c_str());
    return 0;
}
