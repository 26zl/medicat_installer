# Changelog

Notable changes to this repository (both installers, the spec, build and workflows), in the [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) format. The Linux script also keeps a per-version log in [`linux/CHANGELOG.md`](linux/CHANGELOG.md).

Versioned releases are `vX.Y.Z` tags on `main`; CI publishes each on the [Releases page](https://github.com/26zl/medicat_installer/releases) with both exes, the Linux script and a `SHA256SUMS.txt` (how to cut one: [CONTRIBUTING.md](CONTRIBUTING.md#releases)). None has been cut yet. Between releases CI rebuilds the Windows installers from every push to `main` and refreshes the rolling [`latest`](https://github.com/26zl/medicat_installer/releases/tag/latest) release (installer version `1.0.<CI run number>`), and the Linux script is fetched from `main`. Earlier history is in the git log.

## [Unreleased]

### Fixed

- Windows installer: `7za.exe`, `aria2c.exe` and the bundled MD5 manifest are always rewritten from the embedded resources into a random folder under `%SystemRoot%\Temp` that only SYSTEM and Administrators can write to (they were reused from `%TEMP%\MedicatInstaller\<pid>` by file size); the MD5 manifest search no longer walks parent folders; the debug menu cannot skip confirmations or checks in release builds; the Yes/No wipe dialog defaults to No; closing the window during an operation asks first; the failure-log upload honours `/no-telemetry` and redacts the profile path, user name and computer name; `.torrent` downloads refuse redirects to plain HTTP; user-writable torrent clients are no longer launched elevated; Explorer is started by full path; the log is opened by wide path. The update-pack confirmation says packs are not authenticated.
- Tools: `build_update_pack.py` rejects unsafe `--remove` entries, `populate_offline.py` validates `--versions`, `prepare_aria2_bundle.py` extracts only from the pinned zip, which it keeps in the cache and re-checks by SHA-256 on every build (an offline rebuild works), `i18n_codegen.py` writes characters above U+FFFF as `\U0001f600` (a `\ud83d\ude00` universal character name is ill-formed C++) and emits valid identifiers and warns about missing keys and placeholder mismatches. CI: the `latest` release is refreshed by its own job (write access, never cancelled mid-publish); `tools/sync_upstream.sh --push` pushes a branch, not main.
- Windows installer: a target on the same physical disk as C:, the Windows drive or the installer's own drive is refused (before, only the drive letters were); the chosen disk's serial, model and size are re-read before Ventoy or format runs and the install stops if the letter now belongs to another disk.
- Windows installer: `preferences.json` is parsed fail-closed (`"session_reports_enabled" : true` with other spacing, or any value other than `true`, no longer turns reports on by accident) and opened with its wide path.
- Windows installer: Ventoy versions from the command line or the GitHub API must be digits and dots; cleanup of Ventoy folders no longer follows junctions; import DLLs load from System32 only.
- Linux installer: the disk is re-identified (size, serial, model) right before it is wiped, archives stored on the target disk are refused, very large disks and RAID/LVM/ZFS members need the typed `CONFIRM`, and Ctrl+C unmounts the stick (script 0027).
- Ingest docs describe the HMAC request signature that upstream commit 015eb04 introduced; the commit itself is merged.
- Linux installer: verification no longer reports "All files verified OK" when `md5sum` never checked the files (a manifest without checksum lines, an unreadable list, a read-only mount). `--verify` exits 1 in that case, and `--install` exits 1 instead of 0 when the manifest could not be resolved or checked.
- Linux installer: `--verify` and the repair step list files whose names contain spaces or an apostrophe again when `md5sum` is a recent coreutils that quotes them in its output (they were reported as failed but never re-extracted; 102 lines of the MediCat manifest name such files).
- Linux installer: a disk that holds `/`, `/boot`, `/home`, `/usr`, `/var`, `/etc`, `/nix` or swap is refused, also over USB and with `--allow-fixed`; the check runs at selection and again right before Ventoy writes.
- Linux installer: the full 7z extract runs with `-y`, so an unattended `--install` cannot block on an overwrite prompt.
- Docs: the minimum drive size is 28 GiB (30 GB), and Ventoy detection on Windows uses the disk layout only.

- Windows installer: Ventoy2Disk is unpacked and run only from the protected tool folder (it used to sit in a user-writable `Ventoy2Disk\` beside the exe and run elevated); the zip is copied there before it is hashed and extracted, so the file cannot be swapped in between. A `Ventoy2Disk\` folder beside the exe is no longer used, so `--offline` needs the zip in `offline\ventoy\`.
- Windows installer: the tool folder is owned by Administrators (`O:BA`), so a normal process of the same user cannot rewrite its permissions; a unit test reads owner and permissions back. Folders left by killed runs are removed at the next exit. If the protected folder cannot be created the tools are not run from the per-user fallback any more.
- Windows installer: the MediCat archive is held open without write sharing from the check until the extract ends, and the solid `.7z` is also checked against the SHA-256 in `spec/medicat.json` in the same read as the MD5 (the split parts have MD5 and SHA-1 only). The install extracts the very file that was locked and checked, not a fresh lookup of the archive path.
- Windows installer: the temporary archive listing is written to the protected folder, not beside the exe; `RawLogTee` closes its file on every path; 7-Zip is called with `-sccUTF-8` and `-scsUTF-8` so non-ASCII names survive the console and list files (a CI test runs the bundled 7za with the installer's own command lines on Norwegian, Polish and Turkish names); the upload size is checked before the 32-bit WinHTTP length is used; reparse points in unpacked extras are not followed; closing the console waits for the worker.
- Windows installer, text and GUI: the refusals "is on the same disk as Windows or this installer" and "is not the disk that was chosen" are translated (own titles), and so are the two error texts that Spanish, French and Polish lacked; the drive choice is read when the scan finishes, and a letter that now stands for another disk (number, serial, model or disk size) is cleared with a notice, while a stick the installer has just partitioned stays selected; an archive with the right MD5 and the wrong SHA-256 is reported as that; Install and the download buttons stay disabled while an operation runs; a second confirmation can no longer take the answer of the first, and a message shown while a question is open counts as "no"; Esc closes the dialogs; Tab, Shift+Tab, Enter and Space work in the main window (drive, option and version controls are tab stops) with a focus rectangle; a use after free in the button and label subclasses on destroy is fixed; shared UI fonts no longer leak per dialog; translation lookups are safe against a language switch; console output no longer stops at the first non-Latin-1 character; the holiday theme's button text has enough contrast; a UTF-8 byte order mark no longer breaks `ventoy_versions.txt`.
- Linux installer: `fetchText` really refuses a redirect to plain HTTP also with wget (see `linux/CHANGELOG.md`); the `.torrent` file is fetched the same way.

### Security

- Windows installer: the files the checks rely on (the MD5 manifest, the Ventoy release list and `sha256.txt`) are fetched with WinHTTP over HTTPS only and may no longer be redirected to plain HTTP; payload downloads keep following redirects and are verified by checksum afterwards.
- Windows installer: `/install`, `/verify` and `/extras` refuse the drive Windows runs from and the drive the installer was started from, not only `C:`, and the drive list (GUI, `/list-drives`, `/allow-fixed`) hides them.
- `tools/populate_offline.py` verifies every Ventoy zip against the release `sha256.txt` before it lands in `offline/ventoy/`, re-checks cached zips and moves a mismatching one aside, exiting 1.
- Windows installer: the downloaded Ventoy zip is checked against the `sha256.txt` of the same release before it is extracted or cached, as the Linux installer already did for the tarball. A zip from the `offline\` cache is copied into the protected tool folder and checked there too when the network answers; it is used unchecked (and logged) only when it does not.
- Windows installer: `format.com` and `cmd.exe` are started by their full `System32` path instead of being looked up next to the elevated installer first.
- `upstream-sync` workflow: the token is read-only by default; the write scopes are granted to the sync job only.

### Added

- Windows installer, from upstream: a release selector and an optional update pack (`MediCat.USB.*.update.7z`) in Advanced options, a **Re-extract** button for the files the last verification failed on, and a holiday theme. An update pack is used only when it was chosen with Browse in the same run, never by `/install` or `/verify`; it is applied after the extract or on its own with **Apply**, its `info.json` may only name plain paths on the drive, and every file it removes or extracts must lie on the drive with no junction or symbolic link on the way. The release selector offers only releases whose MD5 and size the spec pins.
- Versioned releases: pushing a `vX.Y.Z` tag builds the installers with that version and publishes a GitHub release with both exes, the Linux script and `SHA256SUMS.txt` (procedure in `CONTRIBUTING.md`); the rolling `latest` release is unchanged.
- Unit tests for the Python tools in `tests/python/`, run by CI.
- `CONTRIBUTING.md`, `CHANGELOG.md` and `.editorconfig`.
- Linux smoke test: a manifest without checksum lines must fail verification.

### Changed

- `tools/bump_build_number.py` accepts a full release version with a zero patch level (`--set 1.0.0`); a bare build counter still has to be positive.

[Unreleased]: https://github.com/26zl/medicat_installer/commits/main
