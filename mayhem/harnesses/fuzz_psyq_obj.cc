// Fuzzes the PsyQ LNK object parser (PsyqLnkFile::parse), its display() dump, and the ELF
// conversion (writeElf), mirroring tools/psyq-obj-parser's `-d -o out.o` path.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

#include <string>

#include "support/file.h"
#include "supportpsx/psyq-obj.h"

static std::string g_out;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    const char* tmp = getenv("TMPDIR");
    std::string t = std::string(tmp && *tmp ? tmp : "/tmp") + "/psyq-fuzz-XXXXXX";
    int fd = mkstemp(t.data());
    if (fd >= 0) close(fd);
    g_out = t;
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    PCSX::IO<PCSX::File> file(new PCSX::BufferFile(const_cast<uint8_t*>(data), size));
    try {
        auto psyq = PCSX::PsyqLnkFile::parse(file, false, size & 1, true);
        if (!psyq) return 0;
        psyq->display();
        psyq->writeElf("", g_out, false, false);
    } catch (...) {
    }
    return 0;
}
