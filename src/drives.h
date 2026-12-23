#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace medicat {

struct DriveInfo {
    std::wstring letter;   // e.g. L"E:"
    std::wstring label;
    std::wstring kind;     // L"USB", L"VHD", L"HDD"
    uint64_t totalBytes = 0;
    uint64_t freeBytes = 0;
    std::wstring display;
    std::wstring diskId;   // DiskFingerprint(): the disk itself, unchanged by a format or a new partition table
};

struct DriveIdentity {
    DWORD volumeSerial = 0;
    std::vector<DWORD> diskNumbers;
    bool valid = false;
};

// Hardware identity from IOCTL_STORAGE_QUERY_PROPERTY + SetupAPI (USB VID/PID / friendly name).
struct DiskDeviceInfo {
    DWORD diskNumber = 0;
    std::wstring vendor;
    std::wstring product;
    std::wstring revision;
    std::wstring serial;  // hardware serial, not volume serial
    std::wstring busTypeName;
    std::wstring manufacturer;  // SetupAPI SPDRP_MFG
    std::wstring friendlyName;  // SetupAPI SPDRP_FRIENDLYNAME
    std::wstring usbVid;        // 4-digit hex, e.g. 0781
    std::wstring usbPid;        // 4-digit hex
    uint64_t sizeBytes = 0;     // the whole disk, not a volume
    bool removableMedia = false;
    bool valid = false;
};

// Minimum total drive capacity (28 GiB — nominal "32 GB" sticks report ~29.8 GiB).
constexpr uint64_t kMinDriveCapacityBytes = 28ULL * 1024ULL * 1024ULL * 1024ULL;

// Drive letters that are never offered or accepted as a target: C:, the drive Windows runs from
// (GetWindowsDirectoryW) and the drive the installer was started from. Upper-case letters, no colons.
std::wstring GetProtectedDriveLetters();
// The same rule for given paths (always C, plus the drive letter of each path that has one), so it
// can be unit-tested without touching the machine.
std::wstring ProtectedDriveLettersForPaths(const std::wstring& windowsDirectory, const std::wstring& installerPath);
// True when driveLetter ("e", "E:" or "E:\") is one of the protected drives.
bool IsProtectedDrive(const std::wstring& driveLetter);

// The physical disk behind a drive letter right now (disk number, hardware serial, vendor, product, disk size).
// Empty when it cannot be read.
std::wstring DiskFingerprint(const std::wstring& driveLetter);
// DiskFingerprint() plus the volume size. Compared before a destructive step to catch a swapped stick.
std::wstring DriveFingerprint(const std::wstring& driveLetter);
// True when the letter of `now` stood for another physical disk in the list `before`.
bool IsAnotherDisk(const std::vector<DriveInfo>& before, const DriveInfo& now);

// USB + mounted VHD/VHDX drives, never a protected drive. Set includeAllDrives for fixed disks too.
std::vector<DriveInfo> ListTargetDrives(bool includeAllDrives = false);
int DefaultDriveIndex(const std::vector<DriveInfo>& drives);
DriveIdentity GetDriveIdentity(const std::wstring& driveLetter);
DiskDeviceInfo QueryDiskDeviceInfo(DWORD diskNumber);
// First physical disk for the volume letter, or invalid if extents/descriptor unavailable.
DiskDeviceInfo GetDriveDeviceInfo(const std::wstring& driveLetter);
// Append disk=N bus=… vendor="…" product="…" vid=… pid=… (omits empty fields) for diagnostic logs.
std::wstring FormatDiskDeviceInfoFields(const DiskDeviceInfo& info);
std::wstring ResolveDriveLetterAfterVentoy(const std::wstring& expectedLetter, const DriveIdentity& before);
uint64_t GetDriveTotalBytes(const std::wstring& driveLetter);
bool MeetsMinimumDriveCapacity(const std::wstring& driveLetter);
bool MeetsMinimumDriveCapacity(uint64_t totalBytes);
uint64_t GetDriveFreeBytes(const std::wstring& root);
uint64_t GetArchiveUncompressedSize(const std::wstring& sevenZipExe, const std::wstring& archivePath);

// True when the drive letter is still assigned (GetLogicalDrives bit set).
bool IsDriveLetterPresent(const std::wstring& driveLetter);

enum class DestinationDriveStatus {
    Ok,
    Removed,
    IoError,
};

// Checks that a destination root (e.g. E:\) is still mounted and readable.
DestinationDriveStatus CheckDestinationDrive(const std::wstring& root, std::wstring* errorDetail = nullptr);

}  // namespace medicat
