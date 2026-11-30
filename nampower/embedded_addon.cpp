// The NampowerSettings addon, embedded in the DLL. The client loads it from the DLL instead of from
// Interface\AddOns, so the settings UI always matches this nampower and a user's old copy never loads.
//
// How:
//
//   1. The build embeds each of the addon's files (embed/NampowerSettings) as an RCDATA resource and
//      generates a manifest of their paths (cmake/embed_addon.cmake).
//
//   2. A hook on the client's file reader serves every path under Interface\AddOns\NampowerSettings\ from
//      the resources, in a Storm buffer that the caller frees as it frees any file it reads. A path the DLL
//      does not have reads as missing, so a file of an old copy on disk never loads. The file-exists check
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

#include <cstdio>
#include <cstring>

#include <windows.h>

// the linker-defined base of this module, which is its HMODULE
extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace Nampower {
    namespace {
        using namespace EmbeddedAddon;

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
            const void *data;
            size_t size;
        };

        // The embedded file at path relative to Interface\AddOns\; {nullptr, 0} when the DLL has none.
        Bytes FindFile(const char *relativePath) {
            for (int i = 0; i < static_cast<int>(sizeof(kFiles) / sizeof(kFiles[0])); ++i) {
                if (!SamePath(relativePath, kFiles[i])) {
                    continue;
                }
                auto const self = reinterpret_cast<HMODULE>(&__ImageBase);
                auto const info = FindResourceW(self, MAKEINTRESOURCEW(kResourceId + i), RT_RCDATA);
                auto const handle = info ? LoadResource(self, info) : nullptr;
                if (!handle) {
                    DEBUG_LOG("The embedded " << kFiles[i] << " is missing");
                    return {nullptr, 0};
                }
                return {LockResource(handle), SizeofResource(self, info)};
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
            auto const buffer = static_cast<char *>(alloc(file.size + extraBytes, __FILE__, __LINE__, 0));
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
