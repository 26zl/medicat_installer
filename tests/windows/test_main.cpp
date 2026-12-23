// Console test runner for installer logic that needs no GUI, USB stick or network.
// Built as MedicatTests when CMake is configured with -DMEDICAT_BUILD_TESTS=ON.
#include "archive.h"
#include "cli.h"
#include "downloads.h"
#include "extract.h"
#include "drives.h"
#include "extras.h"
#include "spec_generated.h"
#include "support.h"
#include "update_pack.h"
#include "util.h"
#include "verify.h"

#include <windows.h>
#include <aclapi.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

void Check(const bool condition, const char* what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}

medicat::CliParseResult Parse(std::vector<std::wstring> args) {
    std::vector<wchar_t*> argv;
    static wchar_t program[] = L"MedicatInstaller.exe";
    argv.push_back(program);
    for (std::wstring& arg : args) {
        argv.push_back(arg.data());
    }
    return medicat::ParseCommandLine(static_cast<int>(argv.size()), argv.data());
}

std::wstring WriteTempFile(const std::string& content) {
    wchar_t dir[MAX_PATH]{};
    wchar_t path[MAX_PATH]{};
    if (!GetTempPathW(MAX_PATH, dir) || !GetTempFileNameW(dir, L"mct", 0, path)) {
        return {};
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << content;
    return path;
}

void TestCliParsing() {
    using medicat::CliAction;

    Check(Parse({L"/help"}).options.action == CliAction::Help, "/help selects the help action");
    Check(Parse({L"--version"}).options.action == CliAction::Version, "--version alias is accepted");

    const auto install = Parse({L"/install", L"/drive:E", L"/yes"});
    Check(install.ok && install.options.action == CliAction::Install, "/install /drive:E /yes parses");
    Check(!install.options.drive.empty(), "/drive value is kept");
    Check(install.options.yes, "/yes sets yes");

    Check(Parse({L"/install"}).errorCode == 2, "/install without /drive fails with exit code 2");
    Check(Parse({L"/install", L"/drive:E", L"/quiet"}).errorCode == 2, "/quiet without /yes is rejected");
    Check(Parse({L"/verify", L"/drive:E", L"/gpt", L"/nogpt"}).errorCode == 2, "conflicting /gpt and /nogpt");
    Check(Parse({L"/verify", L"/drive:E", L"/bogus"}).errorCode == 2, "unknown flag fails with exit code 2");

    const auto noTelemetry = Parse({L"/verify", L"/drive:E", L"/no-telemetry"});
    Check(noTelemetry.ok && noTelemetry.options.telemetry.has_value() && !*noTelemetry.options.telemetry,
          "/no-telemetry turns session reports off");
    const auto telemetry = Parse({L"/verify", L"/drive:E", L"/telemetry"});
    Check(telemetry.ok && telemetry.options.telemetry.value_or(false), "/telemetry turns session reports on");
    Check(Parse({L"/verify", L"/drive:E", L"/telemetry", L"/no-telemetry"}).errorCode == 2,
          "conflicting telemetry flags are rejected");
    Check(Parse({L"/verify", L"/drive:E", L"/upload-logs"}).options.uploadLogs, "/upload-logs is parsed");
    Check(!Parse({L"/verify", L"/drive:E"}).options.uploadLogs, "log upload is off by default");

    Check(medicat::NormalizeDriveLetter(L"e") == medicat::NormalizeDriveLetter(L"E:\\"),
          "drive letters normalize to one form");
    Check(medicat::IsSupportedLanguage(L"en") && !medicat::IsSupportedLanguage(L"xx"), "language codes are validated");

    Check(Parse({L"/list-extras"}).options.action == CliAction::ListExtras, "/list-extras selects the catalog action");
    const auto extrasOnly = Parse({L"/extras:memtest86plus,caine", L"/drive:E"});
    Check(extrasOnly.ok && extrasOnly.options.action == CliAction::Extras, "/extras with a drive is its own action");
    Check(Parse({L"/extras:all"}).errorCode == 2, "/extras without /drive fails with exit code 2");
    Check(Parse({L"/extras:nope", L"/drive:E"}).errorCode == 2, "unknown catalog id fails with exit code 2");
    const auto installExtras = Parse({L"/install", L"/drive:E", L"/yes", L"/extras:all"});
    Check(installExtras.ok && installExtras.options.action == CliAction::Install &&
              installExtras.options.extras == L"all",
          "/extras rides along with /install");
}

void TestExtrasCatalog() {
    std::vector<const medicat::MediCatExtra*> entries;
    std::wstring error;
    Check(medicat::ResolveExtrasSelection(L"all", entries, error) && entries.size() == medicat::kMediCatExtraCount,
          "\"all\" selects the whole catalog");
    Check(medicat::ResolveExtrasSelection(L"none", entries, error) && entries.empty(), "\"none\" selects nothing");
    Check(medicat::ResolveExtrasSelection(L" memtest86plus , caine ,memtest86plus", entries, error) &&
              entries.size() == 2,
          "ids are trimmed and de-duplicated");
    Check(!medicat::ResolveExtrasSelection(L"nope", entries, error) && !error.empty() && entries.empty(),
          "unknown ids are rejected with a message");
    const std::wstring catalog = medicat::FormatExtrasCatalog();
    Check(catalog.find(L"systemrescue") != std::wstring::npos && catalog.find(L"manual") != std::wstring::npos,
          "the catalog listing names entries and manual downloads");
}

void TestFileHashing() {
    const std::wstring path = WriteTempFile("abc");
    Check(!path.empty(), "temp file for hashing is created");
    if (path.empty()) {
        return;
    }
    std::string md5;
    std::string sha256;
    std::wstring error;
    Check(medicat::ComputeFileMd5(path, md5, error) && md5 == "900150983cd24fb0d6963f7d28e17f72",
          "MD5 of \"abc\" matches the reference vector");
    Check(medicat::ComputeFileSha256(path, sha256, error) &&
              sha256 == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "SHA-256 of \"abc\" matches the reference vector");
    DeleteFileW(path.c_str());
}

void TestProtectedDrives() {
    using medicat::IsProtectedDrive;
    using medicat::ProtectedDriveLettersForPaths;

    Check(ProtectedDriveLettersForPaths(L"C:\\Windows", L"C:\\Users\\me\\MedicatInstaller.exe") == L"C",
          "only C: is protected when Windows and the installer are both on it");
    const std::wstring letters = ProtectedDriveLettersForPaths(L"d:\\WINDOWS", L"E:\\tools\\MedicatInstaller.exe");
    Check(letters.size() == 3 && letters.find(L'C') != std::wstring::npos && letters.find(L'D') != std::wstring::npos &&
              letters.find(L'E') != std::wstring::npos,
          "the Windows drive and the installer's drive are protected, upper-cased, once each");
    Check(ProtectedDriveLettersForPaths(L"", L"\\\\server\\share\\MedicatInstaller.exe") == L"C",
          "no Windows directory and a UNC installer path add no letters");
    Check(IsProtectedDrive(L"c") && IsProtectedDrive(L"C:") && IsProtectedDrive(L"C:\\"),
          "C: is protected in every spelling");
    Check(!IsProtectedDrive(L"") && !IsProtectedDrive(L"?"), "an empty or invalid drive is not reported as protected");

    wchar_t windowsDirectory[MAX_PATH]{};
    GetWindowsDirectoryW(windowsDirectory, MAX_PATH);
    if (windowsDirectory[1] == L':') {
        Check(IsProtectedDrive(std::wstring(1, windowsDirectory[0])), "the drive Windows runs from is protected");
    }
    wchar_t modulePath[MAX_PATH]{};
    GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
    if (modulePath[1] == L':') {
        Check(IsProtectedDrive(std::wstring(1, modulePath[0])), "the drive the test binary runs from is protected");
    }
    for (const medicat::DriveInfo& drive : medicat::ListTargetDrives(true)) {
        Check(!IsProtectedDrive(drive.letter), "the drive list with fixed disks never offers a protected drive");
    }
}

void TestDiskIdentity() {
    medicat::DriveInfo stick;
    stick.letter = L"E:";
    stick.totalBytes = 31000000000ULL;
    stick.diskId = L"1|AAA|Vendor|Stick|32000000000;";
    const std::vector<medicat::DriveInfo> before = {stick};

    medicat::DriveInfo now = stick;
    now.totalBytes -= 32ULL * 1024 * 1024;
    Check(!medicat::IsAnotherDisk(before, now), "a stick the installer has just partitioned is still the same disk");
    now.diskId = L"1|BBB|Vendor|Stick|32000000000;";
    Check(medicat::IsAnotherDisk(before, now), "another stick under the same letter is noticed");
    now.diskId.clear();
    Check(medicat::IsAnotherDisk(before, now), "a disk that can no longer be identified is not kept");
    now.letter = L"F:";
    Check(!medicat::IsAnotherDisk(before, now), "a letter that was not listed before is not a swap");

    const std::wstring disk = medicat::DiskFingerprint(L"C:");
    const uint64_t volumeBytes = medicat::GetDriveTotalBytes(L"C:");
    Check(!disk.empty() && disk == medicat::DiskFingerprint(L"C:"), "the disk behind C: has a stable identity");
    Check(medicat::DriveFingerprint(L"C:") == disk + std::to_wstring(volumeBytes),
          "the check before a wipe also covers the volume size");
    Check(medicat::GetDriveDeviceInfo(L"C:").sizeBytes >= volumeBytes, "a disk is at least as large as its volume");
}

void TestSupportHelpers() {
    using medicat::ParseJsonBoolPreference;
    using medicat::RedactSupportLogText;

    Check(ParseJsonBoolPreference("{\"k\": true}", "k") == std::optional<bool>(true), "preference true is read");
    Check(ParseJsonBoolPreference("{\"k\" : true}", "k") == std::optional<bool>(true), "spacing around the colon is accepted");
    Check(ParseJsonBoolPreference("{\"k\" : false}", "k") == std::optional<bool>(false), "spaced false is false");
    Check(ParseJsonBoolPreference("{\"k\":FALSE}", "k") == std::optional<bool>(false), "anything but true is false");
    Check(ParseJsonBoolPreference("{\"k\":\"true\"}", "k") == std::optional<bool>(false), "a string is not true");
    Check(!ParseJsonBoolPreference("{}", "k").has_value(), "a missing key is nullopt");

    const std::string redacted = RedactSupportLogText("C:\\Users\\Alice\\x on PC-ALICE by alice", "C:\\Users\\Alice",
                                                      "pc-alice", "ALICE");
    Check(redacted == "<profile>\\x on <computer> by <user>", "profile, computer and user names are redacted");
    Check(RedactSupportLogText("ab", "", "", "ab") == "ab", "names shorter than three characters are left alone");
}

void TestPresenceCheck() {
    wchar_t dir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, dir);
    const medicat::MedicatPresenceResult result = medicat::CheckMedicatPresenceOnDrive(dir);
    Check(result.markersTotal > 0, "presence markers are defined");
    Check(!result.likelyInstalled, "an empty folder is not a MediCat stick");
}

std::string PackInfoJson(const std::string& contentRoot, const std::string& manifest, const std::string& remove,
                         const std::string& add) {
    return "{\"version\":\"26.12\",\"base\":\"21.12\",\"contentRoot\":\"" + contentRoot + "\",\"manifest\":\"" +
           manifest + "\",\"archiveMd5\":\"0123456789abcdef0123456789abcdef\",\"remove\":[" + remove +
           "],\"add\":[" + add + "]}";
}

bool ParsesAsPack(const std::string& json) {
    medicat::UpdatePackInfo info;
    std::wstring error;
    return medicat::ParseUpdatePackInfoJson(json, info, error);
}

void TestUpdatePackInfo() {
    const std::string manifest = "MedicatUpdate.md5";
    const std::string add = R"("Bootables/New/tool.iso")";
    Check(ParsesAsPack(PackInfoJson(".", manifest, R"("Bootables/Old", "Tools\\Legacy")", add)),
          "a pack with plain paths on the drive parses");

    // JSON string tokens: a doubled backslash in the JSON is one backslash in the path.
    const char* const unsafePaths[] = {
        R"("")",
        R"("/Windows")",
        R"("\\Windows")",
        R"("\\\\server\\share\\x")",
        R"("//server/share/x")",
        R"("C:\\Windows")",
        R"("C:Windows")",
        R"("Bootables/tool.iso:stream")",
        R"("..")",
        R"("Bootables/../../Windows")",
        R"("Bootables\\..\\..\\Windows")",
        R"("./Bootables")",
        R"("Bootables/.")",
        R"("Bootables/tool.")",
        R"("Bootables/tool ")",
        R"("Bootables/*")",
    };
    for (const char* path : unsafePaths) {
        Check(!ParsesAsPack(PackInfoJson(".", manifest, path, add)), "an unsafe remove[] path is refused");
        Check(!ParsesAsPack(PackInfoJson(".", manifest, "", path)), "an unsafe add[] path is refused");
    }
    Check(!ParsesAsPack(PackInfoJson("", manifest, "", add)), "an empty contentRoot is refused");
    Check(!ParsesAsPack(PackInfoJson("..", manifest, "", add)), "a contentRoot other than . is refused");
    Check(!ParsesAsPack(PackInfoJson(".", "../MedicatUpdate.md5", "", add)),
          "a manifest outside the archive root is refused");
    Check(!ParsesAsPack(PackInfoJson(".", "C:MedicatUpdate.md5", "", add)), "a drive-qualified manifest is refused");
    Check(!ParsesAsPack(PackInfoJson(".", "MedicatUpdate.md5:x", "", add)), "a manifest naming a stream is refused");

    Check(!medicat::ResolveUpdatePackPath(L"").found, "no update pack is used unless one was chosen");
    wchar_t dir[MAX_PATH]{};
    GetTempPathW(MAX_PATH, dir);
    const std::wstring chosen = std::wstring(dir) + L"MediCat.USB.vTest.update.7z";
    {
        std::ofstream out(chosen.c_str(), std::ios::binary | std::ios::trunc);
        out << "x";
    }
    Check(medicat::ResolveUpdatePackPath(chosen).found, "a chosen MediCat.USB.*.update.7z is used");
    DeleteFileW(chosen.c_str());
    Check(!medicat::ResolveUpdatePackPath(chosen).found, "a chosen pack that no longer exists is not used");
    const std::wstring otherName = WriteTempFile("x");
    Check(!medicat::ResolveUpdatePackPath(otherName).found, "a chosen file with another name is not used");
    DeleteFileW(otherName.c_str());
}

void TestMedicatTempDirIsProtected() {
    const std::wstring dir = medicat::GetMedicatTempDir();
    wchar_t windowsDir[MAX_PATH]{};
    GetWindowsDirectoryW(windowsDir, MAX_PATH);
    const std::wstring expectedPrefix = std::wstring(windowsDir) + L"\\Temp\\MedicatInstaller-";
    if (_wcsnicmp(dir.c_str(), expectedPrefix.c_str(), expectedPrefix.size()) != 0) {
        // Not elevated: the folder falls back to the per-user temp. CI runners are elevated.
        Check(GetEnvironmentVariableW(L"GITHUB_ACTIONS", nullptr, 0) == 0, "tool folder is under %SystemRoot%\\Temp");
        std::printf("SKIP: protected tool folder not available (not elevated)\n");
        return;
    }

    PSID owner = nullptr;
    PACL dacl = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    const DWORD rc = GetNamedSecurityInfoW(dir.c_str(), SE_FILE_OBJECT,
                                           OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, &owner, nullptr,
                                           &dacl, nullptr, &descriptor);
    Check(rc == ERROR_SUCCESS && owner && dacl, "tool folder security can be read");
    if (rc != ERROR_SUCCESS || !owner || !dacl) {
        return;
    }

    BYTE adminsBuffer[SECURITY_MAX_SID_SIZE]{};
    BYTE systemBuffer[SECURITY_MAX_SID_SIZE]{};
    DWORD size = sizeof(adminsBuffer);
    CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, adminsBuffer, &size);
    size = sizeof(systemBuffer);
    CreateWellKnownSid(WinLocalSystemSid, nullptr, systemBuffer, &size);

    Check(EqualSid(owner, adminsBuffer), "tool folder is owned by Administrators");

    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0;
    GetSecurityDescriptorControl(descriptor, &control, &revision);
    Check((control & SE_DACL_PROTECTED) != 0, "tool folder does not inherit permissions");

    Check(dacl->AceCount == 2, "tool folder has exactly two access entries");
    bool sawAdmins = false;
    bool sawSystem = false;
    for (WORD i = 0; i < dacl->AceCount; ++i) {
        void* ace = nullptr;
        if (!GetAce(dacl, i, &ace)) {
            continue;
        }
        const auto* allowed = static_cast<const ACCESS_ALLOWED_ACE*>(ace);
        const bool full = allowed->Header.AceType == ACCESS_ALLOWED_ACE_TYPE &&
                          (allowed->Mask & FILE_ALL_ACCESS) == FILE_ALL_ACCESS;
        PSID sid = const_cast<DWORD*>(&allowed->SidStart);
        sawAdmins = sawAdmins || (full && EqualSid(sid, adminsBuffer));
        sawSystem = sawSystem || (full && EqualSid(sid, systemBuffer));
    }
    Check(sawAdmins && sawSystem, "tool folder grants full access to Administrators and SYSTEM only");
    LocalFree(descriptor);
}

int RunToExit(const std::wstring& commandLine, const std::wstring& workingDir) {
    std::vector<wchar_t> cmd(commandLine.begin(), commandLine.end());
    cmd.push_back(L'\0');
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                        workingDir.empty() ? nullptr : workingDir.c_str(), &si, &pi)) {
        return -1;
    }
    WaitForSingleObject(pi.hProcess, 60000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return static_cast<int>(code);
}

// Runs the bundled 7za with the installer's own command lines on names a console code page cannot hold.
void TestExtractWithUnicodeNames() {
    namespace fs = std::filesystem;
    wchar_t buffer[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"MEDICAT_TEST_7ZA", buffer, MAX_PATH) == 0) {
        wcscpy_s(buffer, L"bin\\7z\\x64\\7za.exe");
    }
    std::wstring sevenZa = buffer;
    wchar_t full[MAX_PATH]{};
    if (GetFullPathNameW(sevenZa.c_str(), MAX_PATH, full, nullptr) > 0) {
        sevenZa = full;
    }
    if (!medicat::FileExists(sevenZa)) {
        Check(GetEnvironmentVariableW(L"GITHUB_ACTIONS", nullptr, 0) == 0, "the bundled 7za is found for the extract test");
        std::printf("SKIP: bundled 7za not found\n");
        return;
    }

    const std::vector<std::wstring> names = {L"Bl\u00e5b\u00e6rsyltet\u00f8y.txt", L"Za\u017c\u00f3\u0142\u0107 g\u0119\u015bl\u0105 ja\u017a\u0144.txt",
                                             L"\u0130stanbul \u0131\u011fd\u0131r \u015f\u00e7.txt"};
    const fs::path base = fs::path(medicat::GetMedicatTempDir()) / L"unicode_extract_test";
    std::error_code ec;
    fs::remove_all(base, ec);
    // Progress lines are only reported for entries inside a folder, as in the MediCat archive.
    const fs::path folder = L"Tools";
    fs::create_directories(base / L"src" / folder, ec);
    for (const std::wstring& name : names) {
        std::ofstream out(base / L"src" / folder / name, std::ios::binary);
        out << "content of " << "file";
    }
    const std::wstring archive = (base / L"names.7z").wstring();
    Check(RunToExit(L"\"" + sevenZa + L"\" a -t7z -bso0 \"" + archive + L"\" *", (base / L"src").wstring()) == 0,
          "7za can create the test archive");

    const auto contains = [](const std::vector<std::wstring>& seen, const std::wstring& name) {
        for (const std::wstring& line : seen) {
            if (line.find(name) != std::wstring::npos) {
                return true;
            }
        }
        return false;
    };

    std::vector<std::wstring> seenFull;
    const fs::path outFull = base / L"full";
    const medicat::ExtractResult full7z = medicat::Extract7zArchive(
        sevenZa, archive, outFull.wstring(), 0, 0,
        [&](const medicat::ExtractProgress& p) { seenFull.push_back(p.file); }, (base / L"full.log").wstring(), false);
    Check(full7z.success, "a full extract with the installer's command line succeeds");
    for (const std::wstring& name : names) {
        Check(medicat::FileExists((outFull / folder / name).wstring()), "a non-ASCII name lands under its own name (full extract)");
        Check(contains(seenFull, name), "a non-ASCII name is decoded correctly in the progress output (full extract)");
    }

    std::vector<std::wstring> seenList;
    const fs::path outList = base / L"list";
    const medicat::ExtractResult selective = medicat::Extract7zArchiveSelective(
        sevenZa, archive, outList.wstring(), {(folder / names[1]).wstring(), (folder / names[2]).wstring()},
        [&](const medicat::ExtractProgress& p) { seenList.push_back(p.file); }, (base / L"list.log").wstring(), false);
    Check(selective.success, "a list-file extract with the installer's command line succeeds");
    Check(medicat::FileExists((outList / folder / names[1]).wstring()) &&
              medicat::FileExists((outList / folder / names[2]).wstring()),
          "listed non-ASCII names are extracted (list file charset)");
    Check(!medicat::FileExists((outList / folder / names[0]).wstring()), "only the listed names are extracted");
    Check(contains(seenList, names[1]) && contains(seenList, names[2]),
          "non-ASCII names are decoded correctly in the progress output (list extract)");

    fs::remove_all(base, ec);
}

void TestHashesInOneRead() {
    const std::wstring file = WriteTempFile("abc");
    std::string md5;
    std::string sha;
    std::wstring error;
    uint64_t steps = 0;
    uint64_t lastRead = 0;
    uint64_t total = 0;
    const bool ok = medicat::ComputeFileMd5AndSha256(file, md5, sha, error, nullptr, [&](uint64_t read, uint64_t all) {
        ++steps;
        lastRead = read;
        total = all;
    });
    Check(ok, "MD5 and SHA-256 are computed together");
    Check(md5 == "900150983cd24fb0d6963f7d28e17f72", "combined MD5 is right");
    Check(sha == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "combined SHA-256 is right");
    Check(steps == 2 && lastRead == 3 && total == 3, "one pass reports progress from 0 to 100 once");
    DeleteFileW(file.c_str());
}

void TestReleaseTable() {
    Check(medicat::kMediCatReleaseCount >= 1, "at least one MediCat release is offered");
    for (size_t i = 0; i < medicat::kMediCatReleaseCount; ++i) {
        Check(medicat::MediCatReleaseIsPinned(medicat::kMediCatReleases[i]),
              "every offered release pins an MD5 and a size");
    }

    medicat::MediCatReleaseInfo unpinned = medicat::DefaultMediCatRelease();
    unpinned.fullBytes = 1;
    unpinned.md5 = "";
    const std::wstring archive = WriteTempFile("not a MediCat archive");
    medicat::MediCatArchiveInfo info = medicat::InspectMediCatArchive(archive, unpinned);
    std::wstring error;
    Check(!medicat::VerifyMediCatArchiveMd5(info, unpinned, error), "an archive never passes without a pinned MD5");
    Check(info.state != medicat::MediCatArchiveState::Verified,
          "an archive without a pinned MD5 is not marked verified");
    DeleteFileW(archive.c_str());

    // "abc": a matching MD5 alone is not enough once a SHA-256 is pinned.
    medicat::MediCatReleaseInfo pinned = medicat::DefaultMediCatRelease();
    pinned.fullBytes = 3;
    pinned.md5 = "900150983cd24fb0d6963f7d28e17f72";
    pinned.sha256 = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    const std::wstring abc = WriteTempFile("abc");
    medicat::MediCatArchiveInfo good = medicat::InspectMediCatArchive(abc, pinned);
    Check(medicat::VerifyMediCatArchiveMd5(good, pinned, error), "an archive with matching MD5 and SHA-256 passes");
    pinned.sha256 = "0000000000000000000000000000000000000000000000000000000000000000";
    medicat::MediCatArchiveInfo bad = medicat::InspectMediCatArchive(abc, pinned);
    Check(!medicat::VerifyMediCatArchiveMd5(bad, pinned, error), "a matching MD5 with a wrong SHA-256 is rejected");
    Check(bad.state == medicat::MediCatArchiveState::HashMismatch, "a wrong SHA-256 is reported as a hash mismatch");
    std::wstring message;
    std::wstring title;
    Check(!medicat::IsMediCatArchiveReadyForInstall(abc, pinned, message, title) &&
              message.find(L"SHA-256") != std::wstring::npos,
          "the message names SHA-256 when only that differs");

    {
        medicat::ArchiveLock lock;
        std::wstring lockError;
        Check(lock.Acquire(abc, lockError), "the archive can be locked");
        const HANDLE writer = CreateFileW(abc.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                          nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        Check(writer == INVALID_HANDLE_VALUE, "a locked archive cannot be opened for writing");
        if (writer != INVALID_HANDLE_VALUE) {
            CloseHandle(writer);
        }
        Check(!DeleteFileW(abc.c_str()), "a locked archive cannot be deleted or replaced");
        const HANDLE reader = CreateFileW(abc.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                          FILE_ATTRIBUTE_NORMAL, nullptr);
        Check(reader != INVALID_HANDLE_VALUE, "a locked archive can still be read (hashing, 7-Zip)");
        if (reader != INVALID_HANDLE_VALUE) {
            CloseHandle(reader);
        }
    }
    DeleteFileW(abc.c_str());
}

}  // namespace

static_assert(medicat::kMediCatSplitPartCount == 6, "spec: six Google Drive split parts");
static_assert(medicat::kMediCatMirrorCount >= 2, "spec: two mirrors feed the GUI buttons");
static_assert(medicat::kMediCatExtraCount >= 1, "spec: extras catalog is not empty");

int main() {
    TestCliParsing();
    TestExtrasCatalog();
    TestFileHashing();
    TestProtectedDrives();
    TestDiskIdentity();
    TestSupportHelpers();
    TestPresenceCheck();
    TestUpdatePackInfo();
    TestReleaseTable();
    TestMedicatTempDirIsProtected();
    TestExtractWithUnicodeNames();
    TestHashesInOneRead();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
