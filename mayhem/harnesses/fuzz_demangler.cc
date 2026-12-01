// Fuzzes the GNU v2 C++ demangler (PEGTL grammar) used on symbols from loaded binaries.
#include <stddef.h>
#include <stdint.h>

#include <string_view>

#include "support/gnu-c++-demangler.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    try {
        (void)PCSX::GNUDemangler::demangle(std::string_view(reinterpret_cast<const char*>(data), size));
    } catch (...) {
    }
    return 0;
}
