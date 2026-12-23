# C++ Installer — Feature Checklist

Feature checklist for the C++ Windows installer (the upstream project's PowerShell version lived on its `pwsh` branch and is not part of this fork).  
Legend: ✅ done · 🟡 partial · ⬜ not started

---

## Core install flow

| Feature | Status | Notes |
|---------|--------|-------|
| Win32 GUI (drive picker, install button) | ✅ | `src/gui.cpp` |
| Admin elevation (UAC manifest) | ✅ | `requireAdministrator` |
| USB drive detection | ✅ | Removable drives; hides drives under 28 GiB (30 GB) |
| VHD/VHDX drive detection | ✅ | `BusTypeFileBackedVirtual` |
| Skip `C:`, the Windows drive and the installer's own drive | ✅ | `GetProtectedDriveLetters` in `src/drives.cpp`; also enforced for `/drive:` in headless runs |
| Format checkbox (NTFS) | 🟡 | `format.com` only; forced on when Ventoy not on drive |
| Ventoy action checkbox | ✅ | **Install Ventoy** (forced) vs **Update Ventoy** (optional) based on detection |
| MediCat `.7z` extraction | ✅ | Bundled `7za.exe`, byte-based progress |
| Additional Update Pack | ✅ | Optional `MediCat.USB.*.update.7z`, used only when chosen with Advanced Browse in the same run (never picked up beside the exe or in `offline\`, never by `/install` or `/verify`); `info.json` remove/add/manifest must be plain paths on the drive, and every delete or extract target must resolve under the drive root without a junction or symbolic link on the way; overlay after main extract or on its own with **Apply** (asks first); merged MD5 verify. Author with `tools/build_update_pack.py --release MedicatFiles.md5` (diffs version folder vs current release) |
| Post-extract MD5 verification | ✅ | `MedicatFiles.md5` manifest; missing + hash mismatch |
| Progress bar + status bar | ✅ | Single-line status bar below progress; `SetStatusBar` / `PostStatusBar` |
| File log popup during extract/verify | ✅ | Optional listbox window; status bar shows `status.extracting_file` |
| Post-install files (autorun icon) | ✅ | `autorun.ico` written from the embedded icon on install, restored on verify |
| Install log file | ✅ | `medicat_installer.log` |
| Raw 7za extract log | ✅ | `extract.log` (pipe tee, full stdout/stderr) |

---

## Ventoy

| Feature | Status | Notes |
|---------|--------|-------|
| Detect existing Ventoy on selected drive | ✅ | `TestVentoyInstalled` — VTOYEFI disk layout (Ventoy2Disk `IsVentoyPhyDrive` parity) |
| Download latest Ventoy from GitHub | ✅ | GitHub releases; optional pin in Advanced |
| Extract Ventoy zip | ✅ | Bundled `7za.exe` |
| Fresh install `VTOYCLI /I` | ✅ | When format checked or Ventoy not detected |
| Non-destructive upgrade `VTOYCLI /U` | ✅ | Ventoy present + Update Ventoy checked + format off |
| Ventoy warning dialog | ✅ | `ventoy_warning.*` |
| Wipe confirmation dialog | ✅ | `wipe_confirm.*` before install starts |
| Drive letter remap after Ventoy | ✅ | Disk-number tracking; confirm after Ventoy + final check before extract |
| Bundle or download Ventoy2Disk | ✅ | Download (or `offline\` zip) into the protected tool folder, `Ventoy2Disk\` there |
| Advanced: pin Ventoy version | ✅ | Optional version combo under Advanced options |
| GPT / Secure Boot options | ✅ | Advanced: GPT checkbox + Secure Boot (`/GPT` / `/NOSB`) |

---

## File checking

| Feature | Status | Notes |
|---------|--------|-------|
| **Check USB Files** button | ✅ | Standalone MD5 verify on selected drive |
| Embedded `MedicatFiles.md5` | ✅ | Bundled in exe, extracted at runtime to the protected tool folder |
| Verify files via MD5/hash | ✅ | Runs automatically after install extract |
| Show pass/fail summary | ✅ | Log + `failed_files.txt` on failure |
| Re-extract failed files (selective) | ✅ | `Extract7zArchiveSelective` via `7za @list`; `reextract.log` |
| **Re-extract** main button | ✅ | Reads `failed_files.txt`, selective extract + re-verify; enabled when list + MediCat + archive present |
| **Update** main button | ✅ | Applies a `MediCat.USB.*.update.7z` pack after a confirmation; packs are not signed or authenticated |
| Re-extract prompt window | ✅ | Dedicated window with failed-file list + **Re-extract** button |
| Re-verify after re-extract | ✅ | Normal success message if all pass |
| Still-failed hint (AV/firewall) | ✅ | `messages.verify_still_failed_after_reextract` |
| Support log upload (Discord keyword) | ✅ | Yes/No prompt after a failure (`/upload-logs` headless); `.log`/`.txt` only; keyword shown as Diag code |

---

## Drive list / UX

| Feature | Status | Notes |
|---------|--------|-------|
| **Refresh drives** button | ⬜ | PS: `refresh_button` (list refreshes on show-all toggle / language change) |
| **Show all drives** checkbox | ✅ | Fixed disks (HDD/SSD) ≥ 28 GiB; the protected drives stay hidden |
| Default select first VHD | ✅ | |
| Drive size / free display | ✅ | `ui.drive_format`; volume label when set |
| Cancel button | ⬜ | PS had cancel |
| Internet check before install | ✅ | `TestInternetConnection` when Ventoy step runs |
| Archive download mirrors | ✅ | Missing-archive panel + offline cache paths; HTTP via `aria2c`; Torrent button uses bundled aria2 BitTorrent |

---

## Translations (i18n)

| Feature | Status | Notes |
|---------|--------|-------|
| `translations.json` shared format | ✅ | `i18n/translations.json` |
| Build-time codegen | ✅ | `tools/i18n_codegen.py` |
| Auto-detect OS language | ✅ | `en` / `es` / `fr` / `pl` / `tr` |
| In-app language selector | ✅ | Header combo; live UI refresh |
| All UI strings via i18n | 🟡 | Main window + Ventoy + re-extract wired |
| Language override setting | ✅ | `/lang:xx` on the command line ([`CLI.md`](CLI.md)) |

---

## Binaries / dependencies

| Feature | Status | Notes |
|---------|--------|-------|
| Bundle `7za.exe` in exe | ✅ | `bundle.cpp` |
| Bundle `aria2c.exe` in exe | ✅ | Gzipped official binary; 16 connections for file downloads |
| Ventoy zip extraction | ✅ | Same bundled `7za.exe`; no second 7-Zip binary |
| SevenZipSharp / `lib/` | ⬜ | **Not needed** — 7za subprocess only |
| Extras catalog (`spec/extras.json`) | 🟡 | CLI only: `/extras:LIST` alone or with `/install` / `/verify`, `/list-extras`; downloads via bundled aria2c, checksum-verified, zip images unpacked with 7za; no GUI picker yet |

---

## Suggested next work

1. **Refresh drives** button — explicit UI control
2. **Cancel** button during install
3. **Extras catalog in the Windows GUI** — the Linux installer already downloads `spec/extras.json` entries; `kMediCatExtras[]` is generated for the C++ side

---

## Reference

PowerShell implementation: upstream's `pwsh` branch (historical)  
- `MedicatInstaller.ps1` — main GUI  
- `Extract-Archive.ps1` — extraction (replaced by `src/extract.cpp`)
