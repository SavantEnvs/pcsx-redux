// Fuzzes the PPF (PlayStation Patch Format v1/v2/v3) loader the CD-ROM layer uses on disc images:
// PCSX::PPF::load reads <image>.ppf next to the image, parses the header, the optional
// FILE_ID.DIZ trailer and the patch records, and merges them per sector (injectPatch/simplify).
// The loaded patches are then applied to a few sectors (maybePatchSector) and written back out as
// a PPF1 file (save), as the emulator does.
#include "cdrom/ppf.h"

#include <string.h>

#include "tool_driver.h"

static std::string g_dir;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
    g_dir = mayhem::scratchDir("ppf");
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    if (g_dir.empty()) return 0;
    std::string ppfPath = g_dir + "/in.ppf", out = g_dir + "/out.ppf";
    if (!mayhem::writeFile(ppfPath, data, size)) return 0;
    PCSX::PPF ppf;
    if (ppf.load(g_dir + "/in.bin")) {
        uint8_t sector[2352];
        for (uint32_t lba = 0; lba < 4; lba++) {
            memset(sector, 0, sizeof(sector));
            ppf.maybePatchSector(sector, PCSX::IEC60908b::MSF(lba + 150));
        }
        ppf.save(g_dir + "/out.bin");
        unlink(out.c_str());
    }
    return 0;
}
