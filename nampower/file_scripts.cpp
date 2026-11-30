#include "main.hpp"

#include "helper.hpp"
#include "offsets.hpp"
#include "logging.hpp"
#include "registration.hpp"

#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <wincrypt.h>
#include <windows.h>

#pragma comment(lib, "Crypt32.lib")

namespace Nampower {
    static constexpr const char *kEncryptedPasswordPrefix = ":encrypted:";

    static bool IsValidFilename(const char *name) {
        return name && name[0] != '\0' && std::strpbrk(name, "<>:\"/\\|?*") == nullptr;
    }

    static bool ValidateLuaFilename(uintptr_t *luaState, const char *filename) {
        if (!IsValidFilename(filename)) {
            luaL_error(luaState, "Invalid or empty filename (must not contain: < > : \" / \\ | ?*)");
            return false;
        }
        return true;
    }

    static bool GetEnvVar(const char *name, std::string &outValue) {
        const DWORD valueLen = GetEnvironmentVariableA(name, nullptr, 0);
        if (valueLen == 0) {
            return false;
        }

        std::vector<char> buffer(valueLen);
        const DWORD copied = GetEnvironmentVariableA(name, buffer.data(), valueLen);
        if (copied == 0 || copied >= valueLen) {
            return false;
        }

        outValue.assign(buffer.data(), copied);
        return true;
    }

    static bool Base64Decode(const std::string &input, std::vector<BYTE> &outBytes) {
        DWORD decodedLen = 0;
        if (!CryptStringToBinaryA(input.c_str(), static_cast<DWORD>(input.size()), CRYPT_STRING_BASE64, nullptr,
                                  &decodedLen, nullptr, nullptr)) {
            return false;
        }

        outBytes.resize(decodedLen);
        if (!CryptStringToBinaryA(input.c_str(), static_cast<DWORD>(input.size()), CRYPT_STRING_BASE64, outBytes.data(),
                                  &decodedLen, nullptr, nullptr)) {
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

    static bool EncryptDpapiBase64(const std::string &plaintext, const std::string &entropy,
                                   std::string &outCiphertextBase64) {
        DATA_BLOB plainBlob = {};
        plainBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(plaintext.data()));
        plainBlob.cbData = static_cast<DWORD>(plaintext.size());

        DATA_BLOB entropyBlob = {};
        if (!entropy.empty()) {
            entropyBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(entropy.data()));
            entropyBlob.cbData = static_cast<DWORD>(entropy.size());
        }

        DATA_BLOB encryptedBlob = {};
        if (!CryptProtectData(&plainBlob, nullptr, entropy.empty() ? nullptr : &entropyBlob, nullptr, nullptr, 0,
                              &encryptedBlob)) {
            return false;
        }

        const bool encoded = Base64Encode(encryptedBlob.pbData, encryptedBlob.cbData, outCiphertextBase64);
        SecureZeroMemory(encryptedBlob.pbData, encryptedBlob.cbData);
        LocalFree(encryptedBlob.pbData);
        return encoded;
    }

    static bool DecryptDpapiBase64(const std::string &ciphertextBase64, const std::string &entropy,
                                   std::string &outPlaintext) {
        std::vector<BYTE> encryptedBytes;
        if (!Base64Decode(ciphertextBase64, encryptedBytes)) {
            return false;
        }

        DATA_BLOB encryptedBlob = {};
        encryptedBlob.pbData = encryptedBytes.data();
        encryptedBlob.cbData = static_cast<DWORD>(encryptedBytes.size());

        DATA_BLOB entropyBlob = {};
        if (!entropy.empty()) {
            entropyBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(entropy.data()));
            entropyBlob.cbData = static_cast<DWORD>(entropy.size());
        }

        DATA_BLOB decryptedBlob = {};
        if (!CryptUnprotectData(&encryptedBlob, nullptr, entropy.empty() ? nullptr : &entropyBlob, nullptr, nullptr, 0,
                                &decryptedBlob)) {
            return false;
        }

        outPlaintext.assign(reinterpret_cast<char *>(decryptedBlob.pbData), decryptedBlob.cbData);
        SecureZeroMemory(decryptedBlob.pbData, decryptedBlob.cbData);
        LocalFree(decryptedBlob.pbData);
        return true;
    }

    static std::wstring Utf8ToWide(const std::string &utf8) {
        if (utf8.empty()) {
            return {};
        }
        const int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
        if (len <= 0) {
            return {};
        }
        std::wstring wide(len, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), &wide[0], len);
        return wide;
    }

    static std::string WideToUtf8(const std::wstring &wide) {
        if (wide.empty()) {
            return {};
        }
        const int len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
        if (len <= 0) {
            return {};
        }
        std::string utf8(len, '\0');
        WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), &utf8[0], len, nullptr, nullptr);
        return utf8;
    }

    static bool EnsureDirectoryExists(const char *baseDir) {
        if (CreateDirectoryW(Utf8ToWide(baseDir).c_str(), nullptr) != 0) {
            return true;
        }

        const DWORD errorCode = GetLastError();
        return errorCode == ERROR_ALREADY_EXISTS;
    }

    static std::string BuildPath(const char *baseDir, const char *filename, bool forceTxtExtension) {
        std::string fileNameStr(filename);

        if (forceTxtExtension) {
            fileNameStr += ".txt";
        }

        std::string fullPath(baseDir);
        fullPath += "\\";
        fullPath += fileNameStr;
        return fullPath;
    }

    static bool TryGetFullPath(const std::string &inputPath, std::string &outFullPath) {
        const std::wstring wideInput = Utf8ToWide(inputPath);
        wchar_t buffer[MAX_PATH] = {};
        const DWORD result = GetFullPathNameW(wideInput.c_str(), MAX_PATH, buffer, nullptr);
        if (result == 0 || result >= MAX_PATH) {
            return false;
        }

        outFullPath = WideToUtf8(std::wstring(buffer, result));
        return true;
    }

    static bool ResolveValidatedPath(const char *baseDir, const char *filename, bool forceTxtExtension,
                                     std::string &outPath) {
        if (!filename || filename[0] == '\0') {
            return false;
        }

        std::string baseFullPath;
        if (!TryGetFullPath(baseDir, baseFullPath)) {
            return false;
        }

        std::string candidatePath = BuildPath(baseDir, filename, forceTxtExtension);
        std::string candidateFullPath;
        if (!TryGetFullPath(candidatePath, candidateFullPath)) {
            return false;
        }

        std::string basePrefix = baseFullPath;
        if (!basePrefix.empty() && basePrefix.back() != '\\' && basePrefix.back() != '/') {
            basePrefix += "\\";
        }

        if (candidateFullPath.size() <= basePrefix.size()) {
            return false;
        }

        if (_strnicmp(candidateFullPath.c_str(), basePrefix.c_str(), basePrefix.size()) != 0) {
            return false;
        }

        outPath = candidateFullPath;
        return true;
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
        std::string fullPath;
        if (!ResolveValidatedPath(baseDir, filename, forceTxtExtension, fullPath)) {
            return InvalidPathError(baseDir);
        }

        DEBUG_LOG("Attempting to read file from " << baseDir << ": " << fullPath);

        const std::wstring wideFullPath = Utf8ToWide(fullPath);
        const DWORD attributes = GetFileAttributesW(wideFullPath.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            const DWORD errorCode = GetLastError();
            missing = errorCode == ERROR_FILE_NOT_FOUND || errorCode == ERROR_PATH_NOT_FOUND;
            return "Failed to open file for reading.";
        }

        if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            return "Failed to open file for reading.";
        }

        std::ifstream in(wideFullPath, binary ? std::ios::in | std::ios::binary : std::ios::in);
        if (!in) {
            return "Failed to open file for reading.";
        }

        std::ostringstream buf;
        buf << in.rdbuf();
        data = buf.str();
        return nullptr;
    }

    // pushes the contents of the file named by argument 1, or nil when it does not exist
    static uint32_t ReadFileFromDirectory(uintptr_t *luaState, const char *baseDir, bool forceTxtExtension,
                                          bool binary) {
        const char *error;
        {
            std::string data;
            bool missing = false;
            error = ReadFileContents(baseDir, lua_tostring(luaState, 1), forceTxtExtension, binary, data, missing);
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
        if (!EnsureDirectoryExists(baseDir)) {
            return "Failed to create output directory.";
        }

        std::string fullPath;
        if (!ResolveValidatedPath(baseDir, filename, forceTxtExtension, fullPath)) {
            return InvalidPathError(baseDir);
        }

        DEBUG_LOG("Writing file to " << baseDir << ": " << fullPath << (append ? " (append)" : ""));

        std::ios::openmode openMode = std::ios::out | (append ? std::ios::app : std::ios::trunc);
        if (binary) {
            openMode |= std::ios::binary;
        }

        if (append) {
            std::ofstream out(Utf8ToWide(fullPath), openMode);
            if (!out) {
                return "Failed to open file for writing.";
            }
            return out.write(content, contentLength) ? nullptr : "Failed to write file.";
        }

        // Truncating writes go to a temp file that is then renamed over the destination, so a crash during the
        // write doesn't leave the original file empty or corrupt.
        const std::wstring wideFull = Utf8ToWide(fullPath);
        const std::wstring wideTemp = wideFull + L".tmp";

        bool written;
        {
            std::ofstream out(wideTemp, openMode);
            if (!out) {
                return "Failed to open temp file for writing.";
            }
            written = static_cast<bool>(out.write(content, contentLength));
        }

        if (!written) {
            DeleteFileW(wideTemp.c_str());
            return "Failed to write temp file.";
        }

        if (!MoveFileExW(wideTemp.c_str(), wideFull.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            DeleteFileW(wideTemp.c_str());
            return "Failed to rename temp file to destination.";
        }

        return nullptr;
    }

    // writes the string at contentIndex with its length, so binary content may hold NUL bytes
    static uint32_t WriteFileToDirectory(uintptr_t *luaState, const char *baseDir, bool forceTxtExtension,
                                         const char *filename, bool append, bool binary, int contentIndex) {
        auto const content = lua_tostring(luaState, contentIndex);
        if (!content) {
            luaL_error(luaState, "WriteCustomFile: invalid content");
            return 0;
        }

        auto const error = WriteFileContents(baseDir, forceTxtExtension, filename, append, binary, content,
                                             lua_strlen(luaState, contentIndex));
        if (error) {
            luaL_error(luaState, "%s", error);
        }
        return 0;
    }

    uint32_t __fastcall Script_WriteCustomFile(uintptr_t *luaState) {
        const int argCount = lua_gettop(luaState);
        if (argCount < 2 || argCount > 3) {
            luaL_error(luaState, "Usage: WriteCustomFile(filename, content, [mode])");
            return 0;
        }

        if (!lua_isstring(luaState, 1) || !lua_isstring(luaState, 2)) {
            luaL_error(luaState, "Usage: WriteCustomFile(filename, content, [mode])");
            return 0;
        }

        const auto *filename = lua_tostring(luaState, 1);
        if (!ValidateLuaFilename(luaState, filename)) {
            return 0;
        }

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
        if (!lua_isstring(luaState, 1)) {
            luaL_error(luaState, "Usage: ReadCustomFile(filename)");
            return 0;
        }

        const auto *filename = lua_tostring(luaState, 1);
        if (!ValidateLuaFilename(luaState, filename)) {
            return 0;
        }
        return ReadFileFromDirectory(luaState, "CustomData", false, true);
    }

    uint32_t __fastcall Script_CustomFileExists(uintptr_t *luaState) {
        if (!lua_isstring(luaState, 1)) {
            luaL_error(luaState, "Usage: CustomFileExists(filename)");
            return 0;
        }

        const auto *filename = lua_tostring(luaState, 1);
        if (!ValidateLuaFilename(luaState, filename)) {
            return 0;
        }

        const char *error;
        {
            std::string fullPath;
            if (!ResolveValidatedPath("CustomData", filename, false, fullPath)) {
                error = InvalidPathError("CustomData");
            } else {
                const DWORD attributes = GetFileAttributesW(Utf8ToWide(fullPath).c_str());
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
        if (!lua_isstring(luaState, 1)) {
            luaL_error(luaState, "Usage: ImportFile(filename)");
            return 0;
        }

        const auto *filename = lua_tostring(luaState, 1);
        if (!ValidateLuaFilename(luaState, filename)) {
            return 0;
        }

        // Imports are text files
        return ReadFileFromDirectory(luaState, "Imports", true, false);
    }

    uint32_t __fastcall Script_ExportFile(uintptr_t *luaState) {
        if (lua_gettop(luaState) != 2 || !lua_isstring(luaState, 1) || !lua_isstring(luaState, 2)) {
            luaL_error(luaState, "Usage: ExportFile(filename, text)");
            return 0;
        }

        const auto *filename = lua_tostring(luaState, 1);
        if (!ValidateLuaFilename(luaState, filename)) {
            return 0;
        }

        return WriteFileToDirectory(luaState, "Imports", true, filename, false, false, 2);
    }

    uint32_t __fastcall Script_ExecuteCustomLuaFile(uintptr_t *luaState) {
        if (!lua_isstring(luaState, 1)) {
            luaL_error(luaState, "Usage: ExecuteCustomLuaFile(filename)");
            return 0;
        }

        const auto *filename = lua_tostring(luaState, 1);
        if (!ValidateLuaFilename(luaState, filename)) {
            return 0;
        }

        const char *dot = std::strrchr(filename, '.');
        if (!dot || _stricmp(dot, ".lua") != 0) {
            luaL_error(luaState, "ExecuteCustomLuaFile: filename must end with .lua");
            return 0;
        }

        {
            std::string validatedFullPath;
            if (ResolveValidatedPath("CustomData", filename, false, validatedFullPath)) {
                std::string relativePath = BuildPath("CustomData", filename, false);
                DEBUG_LOG("Executing Lua file: " << validatedFullPath);
                auto const executeFile =
                    reinterpret_cast<uint32_t(__fastcall *)(char *filePath, int *updateMD5, int *cStatus)>(
                        Offsets::FrameScript_ExecuteFile);
                executeFile(const_cast<char *>(relativePath.c_str()), nullptr, nullptr);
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

        auto *password = lua_tostring(luaState, 1);
        if (!password) {
            luaL_error(luaState, "EncryptPassword: invalid password");
            return 0;
        }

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

        auto *username = lua_tostring(luaState, 1);
        auto *encryptedPasswordBase64 = lua_tostring(luaState, 2);
        if (!username || !encryptedPasswordBase64) {
            luaL_error(luaState, "EncryptedServerLogin: invalid username or encrypted password");
            return 0;
        }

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
                    reinterpret_cast<void(__fastcall *)(char *username, char *password)>(
                        Offsets::CGlueMgr_DefaultServerLogin);
                defaultServerLogin(username, const_cast<char *>(decryptedPassword.c_str()));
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
