// Fuzzes PCSX::BinaryLoader::load: PS-EXE, CPE, PSF (zlib + _lib chains), ELF, symbol maps —
// the loader behind exe2elf/exe2iso/ps1-packer and the emulator's -loadexe. Same as exe2elf:
// the destination is a Mem4G, the 4GB sparse PSX address space.
#include <stddef.h>
#include <stdint.h>

#include <map>
#include <string>
#include <vector>

#include "support/file.h"
#include "support/mem4g.h"
#include "supportpsx/binloader.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    PCSX::IO<PCSX::File> in(new PCSX::BufferFile(const_cast<uint8_t*>(data), size));
    PCSX::IO<PCSX::Mem4G> memory(new PCSX::Mem4G());
    PCSX::BinaryLoader::Info info;
    std::map<uint32_t, std::string> symbols;
    try {
        if (PCSX::BinaryLoader::load(in, memory, info, symbols)) {
            // Read back what was loaded, as exe2elf does before writing the ELF.
            if (memory->actualSize() > 0 && memory->actualSize() < (64u << 20)) {
                std::vector<uint8_t> out(memory->actualSize());
                memory->readAt(out.data(), out.size(), memory->lowestAddress());
            }
        }
    } catch (...) {
        // The loader reports malformed input by throwing.
    }
    return 0;
}
