// Fuzzes tools/modconv end to end: the MOD header/pattern/sample deserializer (BinStruct ModFile),
// the loop stretching of every sample (--stretch all), ADPCM encoding and the .hit/.smp writers.
// Driven exactly like the CLI:
//   modconv <in.mod> -o <out.hit> -s <out.smp> --stretch all
#include "tool_driver.h"

extern int modconv_main(int argc, char** argv);

static std::string g_dir;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    g_dir = mayhem::scratchDir("modconv");
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (g_dir.empty()) return 0;
    std::string in = g_dir + "/in.mod", hit = g_dir + "/out.hit", smp = g_dir + "/out.smp";
    if (!mayhem::writeFile(in, data, size)) return 0;
    mayhem::runTool(modconv_main, {"modconv", in, "-o", hit, "-s", smp, "--stretch", "all"});
    unlink(hit.c_str());
    unlink(smp.c_str());
    return 0;
}
