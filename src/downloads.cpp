#include "downloads.h"

namespace medicat {

const MediCatReleaseInfo kMediCatReleases[] = {
    {
        kMediCatVersion,
        kMediCatArchiveFileName,
        kMediCatArchiveFullBytes,
        kMediCatArchiveMd5,
        kDownloadMirror1Url,
        kDownloadMirror2Url,
        kDownloadTorrentUrl,
        kDownloadMagnetUrl,
        kDownloadGoogleDriveUrl,
        kDownloadMegaUrl,
    },
    {
        L"26.12",
        L"MediCat.USB.v26.12.7z",
        0,
        "",
        L"",
        L"",
        L"",
        L"",
        L"",
        L"",
    },
};

const size_t kMediCatReleaseCount = sizeof(kMediCatReleases) / sizeof(kMediCatReleases[0]);

}  // namespace medicat
