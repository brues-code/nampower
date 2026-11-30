#include "main.hpp"

#include "helper.hpp"
#include "offsets.hpp"
#include "logging.hpp"
#include "registration.hpp"

#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <wincrypt.h>
#include <windows.h>

#pragma comment(lib, "Crypt32.lib")

namespace Nampower {
    static constexpr const char *kEncryptedPasswordPrefix = ":encrypted:";

    // The filename argument 1 holds. Raises usage for a missing one and an error for an empty one or one with a
    // character a filename must not have.
    static const char *FilenameArg(uintptr_t *luaState, const char *usage) {
        if (!lua_isstring(luaState, 1)) {
            luaL_error(luaState, "%s", usage);
        }
        auto const filename = lua_tostring(luaState, 1);
        if (filename[0] == '\0' || std::strpbrk(filename, "<>:\"/\\|?*") != nullptr) {
            luaL_error(luaState, "Invalid or empty filename (must not contain: < > : \" / \\ | ?*)");
        }
        return filename;
    }

    // false for an unset or empty variable
    static bool GetEnvVar(const char *name, std::string &outValue) {
        auto const size = GetEnvironmentVariableA(name, nullptr, 0); // with the terminating NUL
        if (size <= 1) {
            return false;
        }
        outValue.resize(size - 1);
        return GetEnvironmentVariableA(name, &outValue[0], size) == size - 1;
    }

    static bool Base64Decode(const char *input, std::vector<BYTE> &outBytes) {
        // a length of 0 reads input to its NUL
        DWORD decodedLen = 0;
        if (!CryptStringToBinaryA(input, 0, CRYPT_STRING_BASE64, nullptr, &decodedLen, nullptr, nullptr)) {
            return false;
        }

        outBytes.resize(decodedLen);
        if (!CryptStringToBinaryA(input, 0, CRYPT_STRING_BASE64, outBytes.data(), &decodedLen, nullptr, nullptr)) {
            return false;
        }
        outBytes.resize(decodedLen);
        return true;
    }

    static bool Base64Encode(const BYTE *data, DWORD dataLen, std::string &outBase64) {
        DWORD encodedLen = 0;
        if (!CryptBinaryToStringA(data, dataLen, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr, &encodedLen)) {
            return false;
        }

        std::vector<char> encoded(encodedLen);
        if (!CryptBinaryToStringA(data, dataLen, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, encoded.data(),
                                  &encodedLen)) {
            return false;
        }

        if (encodedLen > 0 && encoded[encodedLen - 1] == '\0') {
            --encodedLen;
        }
        outBase64.assign(encoded.data(), encodedLen);
        return true;
    }

    static DATA_BLOB EntropyBlob(const std::string &entropy) {
        return {static_cast<DWORD>(entropy.size()), reinterpret_cast<BYTE *>(const_cast<char *>(entropy.data()))};
    }

    static bool EncryptDpapiBase64(const char *plaintext, const std::string &entropy,
                                   std::string &outCiphertextBase64) {
        DATA_BLOB plainBlob = {static_cast<DWORD>(std::strlen(plaintext)),
                               reinterpret_cast<BYTE *>(const_cast<char *>(plaintext))};
        DATA_BLOB entropyBlob = EntropyBlob(entropy);

        DATA_BLOB encryptedBlob = {};
        if (!CryptProtectData(&plainBlob, nullptr, &entropyBlob, nullptr, nullptr, 0, &encryptedBlob)) {
            return false;
        }

        const bool encoded = Base64Encode(encryptedBlob.pbData, encryptedBlob.cbData, outCiphertextBase64);
        SecureZeroMemory(encryptedBlob.pbData, encryptedBlob.cbData);
        LocalFree(encryptedBlob.pbData);
        return encoded;
    }

    static bool DecryptDpapiBase64(const char *ciphertextBase64, const std::string &entropy,
                                   std::string &outPlaintext) {
        std::vector<BYTE> encryptedBytes;
        if (!Base64Decode(ciphertextBase64, encryptedBytes)) {
            return false;
        }

        DATA_BLOB encryptedBlob = {static_cast<DWORD>(encryptedBytes.size()), encryptedBytes.data()};
        DATA_BLOB entropyBlob = EntropyBlob(entropy);

        DATA_BLOB decryptedBlob = {};
        if (!CryptUnprotectData(&encryptedBlob, nullptr, &entropyBlob, nullptr, nullptr, 0, &decryptedBlob)) {
            return false;
        }

        outPlaintext.assign(reinterpret_cast<char *>(decryptedBlob.pbData), decryptedBlob.cbData);
        SecureZeroMemory(decryptedBlob.pbData, decryptedBlob.cbData);
        LocalFree(decryptedBlob.pbData);
        return true;
    }

    static std::wstring Utf8ToWide(const char *utf8) {
        auto const len = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0); // with the terminating NUL
        if (len <= 1) {
            return {};
        }
        std::wstring wide(len, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, utf8, -1, &wide[0], len);
        wide.resize(len - 1);
        return wide;
    }

    static bool TryGetFullPath(const std::wstring &path, std::wstring &outFullPath) {
        wchar_t buffer[MAX_PATH];
        auto const length = GetFullPathNameW(path.c_str(), MAX_PATH, buffer, nullptr);
        if (length == 0 || length >= MAX_PATH) {
            return false;
        }
        outFullPath.assign(buffer, length);
        return true;
    }

    // The full path of filename in baseDir, with .txt added when forceTxtExtension; false when the path leaves
    // baseDir or is too long
    static bool ResolveValidatedPath(const char *baseDir, const char *filename, bool forceTxtExtension,
                                     std::wstring &outPath) {
        auto const wideBase = Utf8ToWide(baseDir);
        std::wstring basePrefix;
        if (!TryGetFullPath(wideBase, basePrefix) ||
            !TryGetFullPath(wideBase + L'\\' + Utf8ToWide(filename) + (forceTxtExtension ? L".txt" : L""), outPath)) {
            return false;
        }

        if (basePrefix.back() != L'\\' && basePrefix.back() != L'/') {
            basePrefix += L'\\';
        }
        return outPath.size() > basePrefix.size() &&
               _wcsnicmp(outPath.c_str(), basePrefix.c_str(), basePrefix.size()) == 0;
    }

    // luaL_error leaves through longjmp, which skips C++ destructors: a string would leak and a stream would keep
    // its file open. So the work runs in functions that return an error message, and the Lua functions raise it
    // once every C++ object is gone.

    static const char *InvalidPathError(const char *baseDir) {
        return std::strcmp(baseDir, "Imports") == 0
                   ? "Invalid filename/path (must remain inside Imports)."
                   : "Invalid filename/path (must remain inside CustomData).";
    }

    // binary reads the bytes as they are; text mode turns CRLF into LF and ends at a Ctrl-Z byte
    static const char *ReadFileContents(const char *baseDir, const char *filename, bool forceTxtExtension,
                                        bool binary, std::string &data, bool &missing) {
        std::wstring fullPath;
        if (!ResolveValidatedPath(baseDir, filename, forceTxtExtension, fullPath)) {
            return InvalidPathError(baseDir);
        }

        DEBUG_LOG("Attempting to read file from " << baseDir << ": " << filename);

        const DWORD attributes = GetFileAttributesW(fullPath.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            const DWORD errorCode = GetLastError();
            missing = errorCode == ERROR_FILE_NOT_FOUND || errorCode == ERROR_PATH_NOT_FOUND;
            return "Failed to open file for reading.";
        }

        if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            return "Failed to open file for reading.";
        }

        std::ifstream in(fullPath, binary ? std::ios::in | std::ios::binary : std::ios::in);
        if (!in) {
            return "Failed to open file for reading.";
        }

        data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        return nullptr;
    }

    // pushes the contents of the file, or nil when it does not exist
    static uint32_t ReadFileFromDirectory(uintptr_t *luaState, const char *baseDir, const char *filename,
                                          bool forceTxtExtension, bool binary) {
        const char *error;
        {
            std::string data;
            bool missing = false;
            error = ReadFileContents(baseDir, filename, forceTxtExtension, binary, data, missing);
            if (!error) {
                // with its length, so a NUL byte does not end the string
                lua_pushlstring(luaState, data.data(), static_cast<uint32_t>(data.size()));
                return 1;
            }
            if (missing) {
                lua_pushnil(luaState);
                return 1;
            }
        }
        luaL_error(luaState, "%s", error);
        return 0;
    }

    // binary writes the bytes as they are; text mode turns LF into CRLF
    static const char *WriteFileContents(const char *baseDir, bool forceTxtExtension, const char *filename,
                                         bool append, bool binary, const char *content, uint32_t contentLength) {
        if (!CreateDirectoryW(Utf8ToWide(baseDir).c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
            return "Failed to create output directory.";
        }

        std::wstring fullPath;
        if (!ResolveValidatedPath(baseDir, filename, forceTxtExtension, fullPath)) {
            return InvalidPathError(baseDir);
        }

        DEBUG_LOG("Writing file to " << baseDir << ": " << filename << (append ? " (append)" : ""));

        std::ios::openmode openMode = std::ios::out | (append ? std::ios::app : std::ios::trunc);
        if (binary) {
            openMode |= std::ios::binary;
        }

        if (append) {
            std::ofstream out(fullPath, openMode);
            if (!out) {
                return "Failed to open file for writing.";
            }
            return out.write(content, contentLength) ? nullptr : "Failed to write file.";
        }

        // Truncating writes go to a temp file that is then renamed over the destination, so a crash during the
        // write doesn't leave the original file empty or corrupt.
        const std::wstring tempPath = fullPath + L".tmp";

        bool written;
        {
            std::ofstream out(tempPath, openMode);
            if (!out) {
                return "Failed to open temp file for writing.";
            }
            written = static_cast<bool>(out.write(content, contentLength));
        }

        if (!written) {
            DeleteFileW(tempPath.c_str());
            return "Failed to write temp file.";
        }

        if (!MoveFileExW(tempPath.c_str(), fullPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            DeleteFileW(tempPath.c_str());
            return "Failed to rename temp file to destination.";
        }

        return nullptr;
    }

    // writes the string argument at contentIndex with its length, so binary content may hold NUL bytes
    static uint32_t WriteFileToDirectory(uintptr_t *luaState, const char *baseDir, bool forceTxtExtension,
                                         const char *filename, bool append, bool binary, int contentIndex) {
        auto const error = WriteFileContents(baseDir, forceTxtExtension, filename, append, binary,
                                             lua_tostring(luaState, contentIndex), lua_strlen(luaState, contentIndex));
        if (error) {
            luaL_error(luaState, "%s", error);
        }
        return 0;
    }

    uint32_t __fastcall Script_WriteCustomFile(uintptr_t *luaState) {
        constexpr const char *kUsage = "Usage: WriteCustomFile(filename, content, [mode])";
        const int argCount = lua_gettop(luaState);
        if (argCount < 2 || argCount > 3 || !lua_isstring(luaState, 2)) {
            luaL_error(luaState, "%s", kUsage);
            return 0;
        }
        auto const filename = FilenameArg(luaState, kUsage);

        bool append = false;
        if (argCount == 3) {
            const auto *modeStr = lua_isstring(luaState, 3) ? lua_tostring(luaState, 3) : nullptr;
            if (!modeStr || (strcmp(modeStr, "w") != 0 && strcmp(modeStr, "a") != 0)) {
                luaL_error(luaState, "WriteCustomFile: mode must be 'w' or 'a'");
                return 0;
            }
            append = modeStr[0] == 'a';
        }

        // CustomData files hold the bytes they are given
        return WriteFileToDirectory(luaState, "CustomData", false, filename, append, true, 2);
    }

    uint32_t __fastcall Script_ReadCustomFile(uintptr_t *luaState) {
        auto const filename = FilenameArg(luaState, "Usage: ReadCustomFile(filename)");
        return ReadFileFromDirectory(luaState, "CustomData", filename, false, true);
    }

    uint32_t __fastcall Script_CustomFileExists(uintptr_t *luaState) {
        auto const filename = FilenameArg(luaState, "Usage: CustomFileExists(filename)");

        const char *error;
        {
            std::wstring fullPath;
            if (!ResolveValidatedPath("CustomData", filename, false, fullPath)) {
                error = InvalidPathError("CustomData");
            } else {
                const DWORD attributes = GetFileAttributesW(fullPath.c_str());
                if (attributes != INVALID_FILE_ATTRIBUTES) {
                    PushLuaBool(luaState, (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0);
                    return 1;
                }

                const DWORD errorCode = GetLastError();
                if (errorCode == ERROR_FILE_NOT_FOUND || errorCode == ERROR_PATH_NOT_FOUND) {
                    lua_pushnil(luaState);
                    return 1;
                }
                error = "CustomFileExists: failed to check file";
            }
        }
        luaL_error(luaState, "%s", error);
        return 0;
    }

    uint32_t __fastcall Script_ImportFile(uintptr_t *luaState) {
        auto const filename = FilenameArg(luaState, "Usage: ImportFile(filename)");
        // Imports are text files
        return ReadFileFromDirectory(luaState, "Imports", filename, true, false);
    }

    uint32_t __fastcall Script_ExportFile(uintptr_t *luaState) {
        constexpr const char *kUsage = "Usage: ExportFile(filename, text)";
        if (lua_gettop(luaState) != 2 || !lua_isstring(luaState, 2)) {
            luaL_error(luaState, "%s", kUsage);
            return 0;
        }
        auto const filename = FilenameArg(luaState, kUsage);
        return WriteFileToDirectory(luaState, "Imports", true, filename, false, false, 2);
    }

    uint32_t __fastcall Script_ExecuteCustomLuaFile(uintptr_t *luaState) {
        auto const filename = FilenameArg(luaState, "Usage: ExecuteCustomLuaFile(filename)");

        const char *dot = std::strrchr(filename, '.');
        if (!dot || _stricmp(dot, ".lua") != 0) {
            luaL_error(luaState, "ExecuteCustomLuaFile: filename must end with .lua");
            return 0;
        }

        {
            std::wstring validatedFullPath;
            if (ResolveValidatedPath("CustomData", filename, false, validatedFullPath)) {
                // the client takes the path relative to the game folder
                std::string relativePath = std::string("CustomData\\") + filename;
                DEBUG_LOG("Executing Lua file: " << relativePath);
                auto const executeFile =
                    reinterpret_cast<uint32_t(__fastcall *)(char *filePath, int *updateMD5, int *cStatus)>(
                        Offsets::FrameScript_ExecuteFile);
                executeFile(&relativePath[0], nullptr, nullptr);
                return 0;
            }
        }
        luaL_error(luaState, "%s", InvalidPathError("CustomData"));
        return 0;
    }

    uint32_t __fastcall Script_EncryptPassword(uintptr_t *luaState) {
        if (!lua_isstring(luaState, 1)) {
            luaL_error(luaState, "Usage: EncryptPassword(password)");
            return 0;
        }

        auto const password = lua_tostring(luaState, 1);
        if (std::strncmp(password, kEncryptedPasswordPrefix, std::strlen(kEncryptedPasswordPrefix)) == 0) {
            lua_pushstring(luaState, password);
            return 1;
        }

        const char *error;
        {
            std::string entropy;
            std::string encryptedPasswordBase64;
            if (!GetEnvVar("WOW_ENCRYPTION_KEY", entropy)) {
                error = "EncryptPassword: WOW_ENCRYPTION_KEY is not set";
            } else if (!EncryptDpapiBase64(password, entropy, encryptedPasswordBase64)) {
                error = "EncryptPassword: failed to encrypt password";
            } else {
                encryptedPasswordBase64.insert(0, kEncryptedPasswordPrefix);
                lua_pushstring(luaState, encryptedPasswordBase64.c_str());
                return 1;
            }
        }
        luaL_error(luaState, "%s", error);
        return 0;
    }

    uint32_t __fastcall Script_EncryptedServerLogin(uintptr_t *luaState) {
        if (!lua_isstring(luaState, 1) || !lua_isstring(luaState, 2)) {
            luaL_error(luaState, "Usage: EncryptedServerLogin(username, encryptedPasswordBase64String)");
            return 0;
        }

        auto const username = lua_tostring(luaState, 1);
        auto const encryptedPasswordBase64 = lua_tostring(luaState, 2);

        auto const prefixLength = std::strlen(kEncryptedPasswordPrefix);
        if (std::strncmp(encryptedPasswordBase64, kEncryptedPasswordPrefix, prefixLength) != 0) {
            luaL_error(luaState, "EncryptedServerLogin: encrypted password must start with :encrypted:");
            return 0;
        }

        const char *error;
        {
            std::string entropy;
            std::string decryptedPassword;
            if (!GetEnvVar("WOW_ENCRYPTION_KEY", entropy)) {
                error = "EncryptedServerLogin: WOW_ENCRYPTION_KEY is not set";
            } else if (!DecryptDpapiBase64(encryptedPasswordBase64 + prefixLength, entropy, decryptedPassword)) {
                error = "EncryptedServerLogin: failed to decrypt password";
            } else {
                auto const defaultServerLogin =
                    reinterpret_cast<void(__fastcall *)(const char *username, char *password)>(
                        Offsets::CGlueMgr_DefaultServerLogin);
                defaultServerLogin(username, &decryptedPassword[0]);
                return 0;
            }
        }
        luaL_error(luaState, "%s", error);
        return 0;
    }

    const LuaFunctionRegistration kLuaFunctions[] = {
        {"WriteCustomFile", &Script_WriteCustomFile, LuaScope::GameAndGlue},
        {"ReadCustomFile", &Script_ReadCustomFile, LuaScope::GameAndGlue},
        {"CustomFileExists", &Script_CustomFileExists, LuaScope::GameAndGlue},
        {"ImportFile", &Script_ImportFile, LuaScope::GameAndGlue},
        {"ExportFile", &Script_ExportFile, LuaScope::GameAndGlue},
        {"ExecuteCustomLuaFile", &Script_ExecuteCustomLuaFile, LuaScope::GameAndGlue},
        {"EncryptPassword", &Script_EncryptPassword, LuaScope::Glue},
        {"EncryptedServerLogin", &Script_EncryptedServerLogin, LuaScope::Glue},
    };
}
