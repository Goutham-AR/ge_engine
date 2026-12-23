// asset_cooker <source-dir> <output-dir>
// Cooks every .png, .gltf and .glb under <source-dir> into <output-dir> and writes manifest.txt.
// Exits 1 if any asset failed (each failure is printed as "error: <path>: <reason>"), 2 on bad usage.

#include <cstdio>
#include <filesystem>

#include "cook.hh"

int main(int argc, char** argv) {  // NOLINT(bugprone-exception-escape): like vk_caps; allocation failure aborts
    if (argc != 3) {
        std::fprintf(stderr, "usage: asset_cooker <source-dir> <output-dir>\n");
        return 2;
    }
    const ge::cooker::CookReport report = ge::cooker::cook_directory(argv[1], argv[2]);
    for (const auto& error : report.errors) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
    }
    std::printf("asset_cooker: %u file(s) cooked, %zu error(s)\n", report.cooked, report.errors.size());
    return report.errors.empty() ? 0 : 1;
}
