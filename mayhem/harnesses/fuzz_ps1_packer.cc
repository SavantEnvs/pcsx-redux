// Fuzzes tools/ps1-packer's pipeline: BinaryLoader::load of the input executable into a Mem4G,
// then PCSX::PS1Packer::pack (UCL NRV2E compression + stub generation) of what was loaded, as
// tools/ps1-packer/ps1-packer.cc does. The first byte picks the packer options (-raw, -rom,
// -cpe, -booty, -shell, ...) the CLI exposes; the rest is the executable.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

#include <map>
#include <string>

#include "support/file.h"
#include "support/mem4g.h"
#include "supportpsx/binloader.h"
#include "supportpsx/ps1-packer.h"

// The output goes to a scratch file through PosixFile, as the CLI writes its -o file.
static std::string g_out;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    const char* tmp = getenv("TMPDIR");
    std::string t = std::string(tmp && *tmp ? tmp : "/tmp") + "/ps1-packer-fuzz-XXXXXX";
    int fd = mkstemp(t.data());
    if (fd >= 0) close(fd);
    g_out = t;
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (size < 1) return -1;
    uint8_t opt = data[0];
    PCSX::IO<PCSX::File> in(new PCSX::BufferFile(const_cast<uint8_t*>(data + 1), size - 1));
    PCSX::IO<PCSX::Mem4G> memory(new PCSX::Mem4G());
    PCSX::BinaryLoader::Info info;
    std::map<uint32_t, std::string> symbols;
    try {
        if (!PCSX::BinaryLoader::load(in, memory, info, symbols)) return 0;
        if (!info.pc.has_value()) return 0;
        PCSX::PS1Packer::Options options;
        options.raw = opt & 1;
        options.rom = (opt & 2) && !(opt & 0x20);
        options.cpe = opt & 4;
        options.booty = opt & 8;
        options.nokernel = opt & 0x10;
        options.shell = (opt & 0x20) && !options.rom;
        options.resetstack = opt & 0x40;
        options.nopad = opt & 0x80;
        PCSX::IO<PCSX::File> out(new PCSX::PosixFile(g_out.c_str(), PCSX::FileOps::TRUNCATE));
        PCSX::PS1Packer::pack(new PCSX::SubFile(memory, memory->lowestAddress(), memory->actualSize()), out,
                              memory->lowestAddress(), info.pc.value_or(0), info.gp.value_or(0), info.sp.value_or(0),
                              options);
    } catch (...) {
    }
    return 0;
}
