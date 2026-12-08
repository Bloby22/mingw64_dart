// Command-line client for the Dart SDK release API.
//
// Usage:
//   release_client --help
//   release_client --version
//   release_client latest [--channel <channel>]
//   release_client download <version> <destDir>
//       [--channel <channel>] [--os <os>] [--arch <arch>]
//
// The actual fetching/downloading lives in API::FetchDartLatestVersion and
// API::DownloadDartSdk (src/API/release.cpp); this file only parses the
// command line and reports errors. It used to be a byte-for-byte copy of
// src/API/release.cpp, which made the CMake build fail with duplicate
// symbols and no main().

#include "API/release.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

namespace {

constexpr const char* kVersion = "0.1";

void PrintUsage(FILE* out) {
    std::fprintf(out,
        "Usage:\n"
        "  release_client --help\n"
        "  release_client --version\n"
        "  release_client latest [--channel <channel>]\n"
        "  release_client download <version> <destDir>\n"
        "      [--channel <channel>] [--os <os>] [--arch <arch>]\n"
        "\n"
        "Commands:\n"
        "  latest    Print the latest Dart SDK version for a channel\n"
        "            (default channel: stable).\n"
        "  download  Download the Dart SDK archive for a version into\n"
        "            <destDir> and verify its SHA-256 checksum when the\n"
        "            official checksum file is available.\n"
        "\n"
        "Options:\n"
        "  --channel <channel>  Release channel (default: stable)\n"
        "  --os <os>            Operating system (default: windows)\n"
        "  --arch <arch>        Architecture (default: x64)\n");
}

struct Options {
    std::string channel = "stable";
    std::string os = "windows";
    std::string arch = "x64";
};

// Parse one "--name value" or "--name=value" option starting at argv[i].
// Returns the number of argv entries consumed (1 or 2), or 0 if argv[i]
// is not a recognised option for this command.
int ParseOption(int argc, char** argv, int i, Options& opts) {
    std::string_view arg(argv[i]);
    std::string name;
    std::string value;
    bool hasValue = false;

    if (arg.substr(0, 2) != "--") return 0;
    std::size_t eq = arg.find('=');
    if (eq != std::string_view::npos) {
        name = std::string(arg.substr(2, eq - 2));
        value = std::string(arg.substr(eq + 1));
        hasValue = true;
    } else {
        name = std::string(arg.substr(2));
    }
    if (name != "channel" && name != "os" && name != "arch") return 0;
    if (!hasValue) {
        if (i + 1 >= argc) return -1;  // missing value
        value = argv[i + 1];
    }
    if (value.empty()) return -1;
    if (name == "channel") opts.channel = value;
    if (name == "os") opts.os = value;
    if (name == "arch") opts.arch = value;
    return hasValue ? 1 : 2;
}

int CmdLatest(int argc, char** argv) {
    Options opts;
    for (int i = 2; i < argc;) {
        int used = ParseOption(argc, argv, i, opts);
        if (used <= 0) {
            std::fprintf(stderr, "release_client: unexpected argument: %s\n", argv[i]);
            PrintUsage(stderr);
            return 2;
        }
        i += used;
    }
    API::DartSdkVersion v = API::FetchDartLatestVersion(opts.channel);
    std::printf("%s\n", v.version.c_str());
    if (!v.date.empty()) std::printf("date: %s\n", v.date.c_str());
    return 0;
}

int CmdDownload(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "release_client: download needs <version> and <destDir>\n");
        PrintUsage(stderr);
        return 2;
    }
    std::string version = argv[2];
    std::string destDir = argv[3];
    Options opts;
    for (int i = 4; i < argc;) {
        int used = ParseOption(argc, argv, i, opts);
        if (used <= 0) {
            std::fprintf(stderr, "release_client: unexpected argument: %s\n", argv[i]);
            PrintUsage(stderr);
            return 2;
        }
        i += used;
    }
    if (version.empty() || destDir.empty()) {
        std::fprintf(stderr, "release_client: version and destDir must not be empty\n");
        return 2;
    }

    std::uint64_t lastPercent = 0;
    bool shown = false;
    API::DownloadDartSdk(version, destDir, opts.channel, opts.os, opts.arch,
        [&](std::uint64_t done, std::uint64_t total) {
            if (total == 0) return;
            std::uint64_t percent = done * 100 / total;
            if (percent != lastPercent) {
                lastPercent = percent;
                shown = true;
                std::fprintf(stderr, "\rDownloading... %llu%%",
                             static_cast<unsigned long long>(percent));
            }
        });
    if (shown) std::fprintf(stderr, "\n");
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        PrintUsage(stderr);
        return 2;
    }
    std::string cmd = argv[1];
    if (cmd == "--help" || cmd == "-h") {
        PrintUsage(stdout);
        return 0;
    }
    if (cmd == "--version") {
        std::printf("release_client %s\n", kVersion);
        return 0;
    }
    try {
        if (cmd == "latest") return CmdLatest(argc, argv);
        if (cmd == "download") return CmdDownload(argc, argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "release_client: error: %s\n", e.what());
        return 1;
    }
    std::fprintf(stderr, "release_client: unknown command: %s\n", cmd.c_str());
    PrintUsage(stderr);
    return 2;
}
