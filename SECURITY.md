# Security policy

## Supported versions

Only the newest build is supported: the most recent versioned release (`vX.Y.Z` on the [Releases page](https://github.com/26zl/medicat_installer/releases)) once there is one, until then the current `latest` build of the Windows installer, and the Linux script on `main`. The batch-era installers and their packed executables were removed from this fork and are not supported.

## Reporting a vulnerability

Use GitHub's private vulnerability reporting for this repository (Security tab, "Report a vulnerability"). Include the installer version (`MedicatInstaller.exe /version` or `Medicat_Installer.sh --version`), the platform and steps to reproduce. Please do not open a public issue for security problems.

## What the installers do that is security-relevant

- Both installers download Ventoy and the MediCat archive over HTTPS and verify them (Ventoy against the release `sha256.txt`, the solid `.7z` archive by MD5 and SHA-256 (the split parts by MD5 only; the installer keeps the archive open without write sharing from the check until the extract ends), every extracted file by MD5). A Ventoy package supplied locally (`--ventoy-tar` on Linux) is used as-is; on Windows the `offline\` zip is copied into the protected tool folder, checked there against the release `sha256.txt` when the network answers (used unchecked, and logged, when it does not) and only that copy is extracted; Ventoy2Disk.exe runs from the protected folder, never from beside the installer; `tools/populate_offline.py` only keeps a zip in that cache after it matched the release `sha256.txt`, and moves a cached zip aside when it does not.
- Linux installer, redirects: checksum lists, API JSON, the manifest and the `.torrent` file are fetched over HTTPS only, also across redirects (curl `--proto-redir`; for wget the hops are followed by hand, because wget's `--https-only` applies to recursive mode only). Payload downloads through aria2c/wget may still follow a redirect to HTTP and are accepted only when their checksum matches.
- Windows installer, redirects: the files the checks rely on (the MD5 manifest, the Ventoy release list and `sha256.txt`) are fetched with WinHTTP over HTTPS only, and a redirect from HTTPS to plain HTTP fails the request. Payload downloads (the MediCat archive, the Ventoy zip, the extras) may follow such a redirect, because some mirrors use one, and are accepted only when their checksum matches.
- Windows installer, targets: `C:`, the drive Windows runs from, the drive the installer was started from and any volume on the same physical disk as one of them are never offered or accepted, not even with `/allow-fixed /yes`. The chosen disk's serial, model and size are re-read before Ventoy or format runs.
- Windows installer, tools: `7za.exe`, `aria2c.exe` and the MD5 manifest are rewritten from the embedded resources into a random folder under `%SystemRoot%\Temp` that only SYSTEM and Administrators can write to; the manifest search covers only the installer's folder, `offline\` and that folder. The debug menu cannot skip a check or confirmation in release builds.
- Update packs (`MediCat.USB.*.update.7z`) are not signed or authenticated: apply only packs from a source you trust. Path traversal, absolute paths and junctions in a pack are refused.
- Extras from `spec/extras.json` are verified with the checksum the upstream project publishes.
- Nothing is sent to a server without consent; see the telemetry section in the README.
