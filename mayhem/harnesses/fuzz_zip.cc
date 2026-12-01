// Fuzzes PCSX::ZipArchive (central directory / local headers) and reading every member through
// the stored/inflate (ZReader) paths, as the emulator's -archive option does.
#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

#include "support/file.h"
#include "support/zip.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    try {
        PCSX::ZipArchive zip(new PCSX::BufferFile(const_cast<uint8_t*>(data), size));
        if (zip.failed()) return 0;
        std::vector<std::string> names;
        zip.listAllFiles([&](std::string_view n) { names.emplace_back(n); });
        zip.listAllDirectories([&](std::string_view) {});
        uint8_t buf[4096];
        for (auto& n : names) {
            PCSX::IO<PCSX::File> f(zip.openFile(n));
            if (!f || f->failed()) continue;
            size_t total = 0;
            while (total < (16u << 20)) {
                ssize_t r = f->read(buf, sizeof(buf));
                if (r <= 0) break;
                total += r;
            }
        }
    } catch (...) {
    }
    return 0;
}
