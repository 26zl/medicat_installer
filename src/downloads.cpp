#include "downloads.h"

namespace medicat {

namespace {

constexpr MediCatReleaseInfo kReleaseTable[] = {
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
        kMediCatArchiveSha256,
    },
};

constexpr bool AllReleasesPinned() {
    for (const MediCatReleaseInfo& release : kReleaseTable) {
        if (!MediCatReleaseIsPinned(release)) {
            return false;
        }
    }
    return true;
}

// The archive checks trust only a pinned MD5 and size, so no release may be offered without them.
static_assert(AllReleasesPinned(), "every MediCat release needs a pinned MD5 and size");

}  // namespace

const MediCatReleaseInfo* const kMediCatReleases = kReleaseTable;
const size_t kMediCatReleaseCount = sizeof(kReleaseTable) / sizeof(kReleaseTable[0]);

}  // namespace medicat
