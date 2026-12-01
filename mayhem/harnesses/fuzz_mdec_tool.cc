// Fuzzes tools/mdec's `rawdecode` command end to end: the quant/scale table JSON loader
// (nlohmann::json + table validation, loadTables) and the run-level stream decode to PNG.
// tools/mdec/mdec.cc is compiled with -Dmain=mdec_main and driven exactly like the CLI:
//   mdec rawdecode -i <stream> -t <tables.json> -o <out.png> -width 32 -height 32
// Input layout: everything before the first NUL byte is the tables JSON, the rest is the stream.
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <string>
#include <vector>

extern int mdec_main(int argc, char** argv);

static std::string g_dir;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    const char* tmp = getenv("TMPDIR");
    std::string t = std::string(tmp && *tmp ? tmp : "/tmp") + "/mdec-fuzz-XXXXXX";
    if (mkdtemp(t.data())) g_dir = t;
    return 0;
}

static bool writeFile(const std::string& path, const uint8_t* data, size_t size) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (g_dir.empty()) return 0;
    const uint8_t* nul = static_cast<const uint8_t*>(memchr(data, 0, size));
    size_t jsonSize = nul ? size_t(nul - data) : size;
    const uint8_t* stream = nul ? nul + 1 : data + size;
    size_t streamSize = size - jsonSize - (nul ? 1 : 0);
    std::string json = g_dir + "/tables.json", in = g_dir + "/stream.bin", out = g_dir + "/out.png";
    if (!writeFile(json, data, jsonSize) || !writeFile(in, stream, streamSize)) return 0;
    std::vector<std::string> args = {"mdec", "rawdecode", "-i", in, "-t", json, "-o", out, "-width", "32", "-height", "32"};
    std::vector<char*> argv;
    for (auto& a : args) argv.push_back(a.data());
    argv.push_back(nullptr);
    mdec_main(int(args.size()), argv.data());
    unlink(out.c_str());
    return 0;
}
