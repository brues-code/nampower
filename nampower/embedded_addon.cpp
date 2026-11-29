// The NampowerSettings addon, embedded in the DLL. The client loads it from the DLL instead of from
// Interface\AddOns, so the settings UI always matches this nampower and a user's old copy never loads.
//
// How:
//
//   1. The build packs the addon's files (embed/NampowerSettings) into one gzipped RCDATA
//      resource and generates a manifest of their paths (cmake/embed_addon.cmake).
//
//   2. A hook on the client's file reader serves every path under Interface\AddOns\NampowerSettings\ from
//      the pack, in a Storm buffer that the caller frees as it frees any file it reads. A path the pack does
//      not have reads as missing, so a file of an old copy on disk never loads. The file-exists check
//      answers the same way.
//
//   3. A pre-hook on the addon scan parses the addon's toc before the scan runs. The registry is empty
//      there, so the addon is the first record. When the scan reaches a NampowerSettings folder on disk,
//      the parser finds the name already registered and skips it.
//
// The addon shows in the AddOns list like an installed one, so a user can still disable it there.
//
// To work on the addon from disk, create an empty `.nampower-dev` file in Interface\AddOns\NampowerSettings.
// The disk folder then serves every file, as an installed addon's does.

#include "embedded_addon.h"

#include "logging.hpp"
#include "offsets.hpp"
#include "registration.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include <windows.h>

// the linker-defined base of this module, which is its HMODULE
extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace Nampower {
    namespace {
        using namespace EmbeddedAddon;

        constexpr auto kFileCount = sizeof(kFiles) / sizeof(kFiles[0]);

        // the client's file reader: 1 on success, with the content in a Storm buffer with extraBytes zeroed
        // bytes after it, which the caller frees with SMemFree
        using FileReadT = int (__stdcall *)(int archive, const char *path, void **outBuf, size_t *outSize,
                                            size_t extraBytes, int flag1, int flag2);
        using FileExistsT = int (__stdcall *)(const char *path, int mode);
        using ScanAddOnsT = void (__cdecl *)();
        // registers the addon in the folder name, unless one of that name already is
        using ParseAddOnTocT = void (__fastcall *)(const char *name);
        using SMemAllocT = void *(__stdcall *)(size_t size, const char *file, int line, int flags);

        FileReadT FileReadOriginal = nullptr;
        FileExistsT FileExistsOriginal = nullptr;
        ScanAddOnsT ScanAddOnsOriginal = nullptr;

        // set by the addon scan when the disk folder has the developer marker
        bool gServeFromDisk = false;

        char FoldPathChar(char c) {
            if (c == '/') {
                return '\\';
            }
            return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
        }

        // path past prefix, compared ignoring case and slash direction; nullptr when path does not start with it
        const char *SkipPathPrefix(const char *path, const char *prefix) {
            for (; *prefix; ++path, ++prefix) {
                if (FoldPathChar(*path) != FoldPathChar(*prefix)) {
                    return nullptr;
                }
            }
            return path;
        }

        bool SamePath(const char *a, const char *b) {
            for (; FoldPathChar(*a) == FoldPathChar(*b); ++a, ++b) {
                if (*a == '\0') {
                    return true;
                }
            }
            return false;
        }

        // the part of path after Interface\AddOns\ when it lies in the addon's folder, else nullptr
        const char *AddonRelativePath(const char *path) {
            if (path == nullptr) {
                return nullptr;
            }
            auto const relative = SkipPathPrefix(path, "Interface\\AddOns\\");
            if (relative == nullptr) {
                return nullptr;
            }
            auto const rest = SkipPathPrefix(relative, kName);
            return rest != nullptr && FoldPathChar(*rest) == '\\' ? relative : nullptr;
        }

        struct Bytes {
            const uint8_t *data;
            size_t size;
        };

        // Inflates the gzip stream into out, which the stream's trailer sizes: its last 4 bytes hold the
        // inflated size.
        bool Inflate(const uint8_t *source, size_t sourceSize, std::vector<uint8_t> &out) {
            if (sourceSize < 18) {
                return false;
            }
            uint32_t inflatedSize;
            std::memcpy(&inflatedSize, source + sourceSize - 4, sizeof(inflatedSize));
            out.resize(inflatedSize);

            // the client's zlib 1.2.2 z_stream; the functions are __fastcall
            struct ZStream {
                const uint8_t *nextIn;
                uint32_t availIn;
                uint32_t totalIn;
                uint8_t *nextOut;
                uint32_t availOut;
                uint32_t totalOut;
                uint8_t rest[0x38 - 0x18];
            };
            static_assert(sizeof(ZStream) == 0x38, "the client's z_stream");
            using InflateInit2T = int (__fastcall *)(ZStream *stream, int windowBits, const char *version,
                                                     int streamSize);
            using InflateT = int (__fastcall *)(ZStream *stream, int flush);
            using InflateEndT = int (__fastcall *)(ZStream *stream);
            constexpr int kGzipWindowBits = 15 + 16;
            constexpr int kFinish = 4;
            constexpr int kStreamEnd = 1;

            ZStream stream{};
            auto const init = reinterpret_cast<InflateInit2T>(Offsets::zlib_inflateInit2);
            if (init(&stream, kGzipWindowBits, reinterpret_cast<const char *>(Offsets::zlib_version),
                     sizeof(stream)) != 0) {
                return false;
            }
            stream.nextIn = source;
            stream.availIn = static_cast<uint32_t>(sourceSize);
            stream.nextOut = out.data();
            stream.availOut = inflatedSize;
            auto const result = reinterpret_cast<InflateT>(Offsets::zlib_inflate)(&stream, kFinish);
            reinterpret_cast<InflateEndT>(Offsets::zlib_inflateEnd)(&stream);
            return result == kStreamEnd && stream.totalOut == inflatedSize;
        }

        // Splits the inflated pack into its files. The pack opens with an index, each file's size as a
        // decimal line and then an empty line, followed by the files' bytes in index order
        // (cmake/pack_files.cmake). False unless the sizes cover the bytes exactly.
        bool Split(const std::vector<uint8_t> &pack, std::vector<Bytes> &files) {
            auto p = pack.data();
            auto const end = p + pack.size();
            while (p < end && *p != '\n') {
                size_t size = 0;
                while (p < end && *p >= '0' && *p <= '9') {
                    size = size * 10 + (*p++ - '0');
                }
                if (p == end || *p++ != '\n') {
                    return false;
                }
                files.push_back({nullptr, size});
            }
            if (p == end) {
                return false;
            }
            ++p; // the empty line
            for (auto &file: files) {
                if (file.size > static_cast<size_t>(end - p)) {
                    return false;
                }
                file.data = p;
                p += file.size;
            }
            return p == end && files.size() == kFileCount;
        }

        // The embedded file at path relative to Interface\AddOns\; {nullptr, 0} when the pack has none. The
        // first call inflates the pack, which stays for the life of the DLL.
        Bytes FindFile(const char *relativePath) {
            static std::vector<uint8_t> pack;
            static std::vector<Bytes> files;
            static bool loaded = false;

            if (!loaded) {
                loaded = true;
                auto const self = reinterpret_cast<HMODULE>(&__ImageBase);
                auto const info = FindResourceW(self, MAKEINTRESOURCEW(kResourceId), MAKEINTRESOURCEW(10)); // RT_RCDATA
                auto const handle = info ? LoadResource(self, info) : nullptr;
                if (!handle ||
                    !Inflate(static_cast<const uint8_t *>(LockResource(handle)), SizeofResource(self, info), pack) ||
                    !Split(pack, files)) {
                    DEBUG_LOG("The embedded " << kName << " does not unpack");
                    files.clear();
                }
            }

            for (size_t i = 0; i < files.size(); ++i) {
                if (SamePath(relativePath, kFiles[i])) {
                    return files[i];
                }
            }
            return {nullptr, 0};
        }

        int __stdcall FileReadHook(int archive, const char *path, void **outBuf, size_t *outSize, size_t extraBytes,
                                   int flag1, int flag2) {
            auto const relativePath = gServeFromDisk ? nullptr : AddonRelativePath(path);
            if (relativePath == nullptr) {
                auto const fileRead = FileReadOriginal;
                return fileRead(archive, path, outBuf, outSize, extraBytes, flag1, flag2);
            }

            auto const file = FindFile(relativePath);
            if (file.data == nullptr) {
                return 0;
            }

            auto const alloc = reinterpret_cast<SMemAllocT>(Offsets::SMemAlloc);
            auto const buffer = static_cast<uint8_t *>(alloc(file.size + extraBytes, __FILE__, __LINE__, 0));
            if (buffer == nullptr) {
                return 0;
            }
            std::memcpy(buffer, file.data, file.size);
            std::memset(buffer + file.size, 0, extraBytes);
            if (outBuf != nullptr) {
                *outBuf = buffer;
            }
            if (outSize != nullptr) {
                *outSize = file.size;
            }
            return 1;
        }

        int __stdcall FileExistsHook(const char *path, int mode) {
            auto const relativePath = gServeFromDisk ? nullptr : AddonRelativePath(path);
            if (relativePath == nullptr) {
                auto const fileExists = FileExistsOriginal;
                return fileExists(path, mode);
            }
            return FindFile(relativePath).data != nullptr ? 1 : 0;
        }

        // Runs at each login, after the client empties the addon registry.
        void __cdecl ScanAddOnsHook() {
            char marker[MAX_PATH];
            std::snprintf(marker, sizeof(marker), "Interface\\AddOns\\%s\\.nampower-dev", kName);
            auto const fileExists = FileExistsOriginal;
            gServeFromDisk = fileExists(marker, 1) != 0;
            if (gServeFromDisk) {
                DEBUG_LOG("Loading " << kName << " from disk for its .nampower-dev file");
            }

            auto const parseAddOnToc = reinterpret_cast<ParseAddOnTocT>(Offsets::ParseAddOnToc);
            parseAddOnToc(kName);

            auto const scanAddOns = ScanAddOnsOriginal;
            scanAddOns();
        }


        const HookRegistration kHooks[] = {
            {Offsets::FileRead, &FileReadHook, &FileReadOriginal},
            {Offsets::FileExists, &FileExistsHook, &FileExistsOriginal},
            {Offsets::ScanAddOns, &ScanAddOnsHook, &ScanAddOnsOriginal},
        };
    }
}
