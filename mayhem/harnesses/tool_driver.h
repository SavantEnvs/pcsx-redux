// Shared helpers for the harnesses that drive one of pcsx-redux's command line tools in-process.
// The tool's source is compiled with -Dmain=<tool>_main (mayhem/build.sh); the harness writes the
// fuzz input to files in a per-process scratch directory under $TMPDIR and calls the renamed main
// with the same arguments a user would pass. Every input overwrites the same files, so nothing a
// previous input wrote is read by the next one.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <string>
#include <vector>

namespace mayhem {

inline std::string scratchDir(const char* name) {
    const char* tmp = getenv("TMPDIR");
    std::string t = std::string(tmp && *tmp ? tmp : "/tmp") + "/" + name + "-fuzz-XXXXXX";
    return mkdtemp(t.data()) ? t : std::string();
}

inline bool writeFile(const std::string& path, const uint8_t* data, size_t size) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

inline int runTool(int (*toolMain)(int, char**), std::vector<std::string> args) {
    std::vector<char*> argv;
    for (auto& a : args) argv.push_back(a.data());
    argv.push_back(nullptr);
    return toolMain(int(args.size()), argv.data());
}

}  // namespace mayhem
