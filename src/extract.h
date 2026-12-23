#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace medicat {

struct ExtractProgress {
    int percent = 0;
    std::wstring file;
    uint64_t bytesWritten = 0;
    uint64_t totalBytes = 0;
};

struct ExtractResult {
    bool success = false;
    bool cancelled = false;
    bool driveRemoved = false;
    bool ioError = false;
    int exitCode = -1;
    std::wstring error;
    std::wstring detail;
};

using ProgressCallback = std::function<void(const ExtractProgress&)>;

// User-facing text: exit code line plus a short detail excerpt (for dialogs).
std::wstring FormatExtractFailureMessage(const ExtractResult& result);

// The 7-Zip command line of an extract; listPath (UTF-8 list file of entries) is empty for a full extract.
// Shared with the tests, which run the bundled 7za with exactly this line.
std::wstring BuildExtractCommandLine(const std::wstring& sevenZipExe, const std::wstring& archivePath,
                                     const std::wstring& dest, const std::wstring& listPath = L"");

ExtractResult Extract7zArchive(
    const std::wstring& sevenZipExe,
    const std::wstring& archivePath,
    const std::wstring& destinationRoot,
    uint64_t totalUncompressedBytes,
    uint64_t initialFreeBytes,
    ProgressCallback onProgress,
    const std::wstring& logFilePath = L"",
    bool monitorDestinationDrive = true);

// Selectively extract only specific archive entries into destinationRoot.
// `relativePaths` should match archive entry paths (e.g. "Ventoy/..." or "EFI\\...").
// monitorDestinationDrive: when true, abort if the destination drive letter disappears
// (USB re-extract). Keep false for temp-folder extracts (update pack metadata/content).
ExtractResult Extract7zArchiveSelective(
    const std::wstring& sevenZipExe,
    const std::wstring& archivePath,
    const std::wstring& destinationRoot,
    const std::vector<std::wstring>& relativePaths,
    ProgressCallback onProgress,
    const std::wstring& logFilePath = L"",
    bool monitorDestinationDrive = false);

}  // namespace medicat
