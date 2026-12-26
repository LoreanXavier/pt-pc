"""

    python tools/ci/release.py --dest <releases folder> --out <dir> --version 1.0.0

It builds the developer build pt, the release game pt_release (PT_RELEASE_LOCKS, the loop browser locked until the game is
finished once), its portable zip, the release setup. Update metadata comes directly from the GitHub Releases API
(docs/updates.md); no metadata file is attached to the release.

--linux-setup <name> also makes the Linux setup (docs/installer.md, Linux): the cross build of the same game and
pt_setup_linux (tools/linux/cross_build.sh, PT_LINUX_SYSROOT or --linux-sysroot), its portable zip with the loop browser
previews the Windows package shot, the helper published for linux-x64, the payload and the stamped setup as --dest/<folder>/<name>;
The updater discovers its release asset. --linux-only skips the Windows steps and makes the Linux setup from a folder the Windows run left.

The large files stay on the PC under --dest/<stamp> (or --dest/--name); --out gets a short report (release.json, release.log).
--version is this release's version (PT_VERSION, shown by the game and the setup and compared by the update check).
PT_SLOT names a wrapper script the builds go through.

The in-game update (docs/updates.md, "Signed update manifest"): after the setups are built and stamped, the update manifest (the
version, each setup's size and SHA-256 before the trailer, the files its payload installs and where they lie) is signed with the
release key (tools/ci/release_signing.py, --signing-keys, default %USERPROFILE%\\pt-release-keys) and appended with its signature
to each setup (tools/ci/signed_trailer.py). The release carries no separate manifest file: only the setups, the portable zips and
the macOS zips. A run without the key fails; the key is never copied into the release or the repository.

The installer needs the LGPL LibOrbisPkg source: --liborbis, else the first LibOrbisPkg-* folder under this repository's
dump/ (one or two levels down). It is copied into build/, patched there
(tools/patch_liborbis_readers.py, net10.0) and the extraction helper is published from it (dotnet publish, win-x64).
"""
from __future__ import annotations

import argparse
import datetime
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys

REPO = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tools" / "ci"))
BUILD = REPO / "build" / "release"
# the public release page (docs/updates.md)
GITHUB_REPO = "https://github.com/LoreanXavier/pt-pc"
SETUP_NAME = "P.T.PC.Port.Setup.exe"

p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
p.add_argument("--dest", type=pathlib.Path, required=True)
p.add_argument("--out", type=pathlib.Path, required=True)
p.add_argument("--name", help="the folder under --dest (default: a date and time stamp)")
p.add_argument("--liborbis", type=pathlib.Path)
p.add_argument("--version", required=True, help="this release's version, e.g. 1.0.0 (PT_VERSION)")
p.add_argument("--notes", default="", help="one short line recorded in the local release report")
p.add_argument("--legacy-update-manifest", action="store_true", help="1.0.2 only: publish one final latest.json for existing 1.0.1 notifications")
p.add_argument("--linux-setup", help="also make the Linux setup, as this file name under the release folder; use P.T.PC.Port.Setup-linux for direct update links")
p.add_argument("--linux-sysroot", type=pathlib.Path, default=pathlib.Path(os.environ.get("PT_LINUX_SYSROOT") or REPO.parent / "pt-linux-env" / "sysroot"),
               help="the Debian sysroot of tools/linux/make_sysroot.py (default: PT_LINUX_SYSROOT or pt-linux-env/sysroot beside the checkout)")
p.add_argument("--linux-only", action="store_true", help="only the Linux setup (--linux-setup), from the Windows package a previous run left under --name")
p.add_argument("--signing-keys", type=pathlib.Path, default=None,
               help="the folder with the release signing key (default: PT_RELEASE_KEYS or %%USERPROFILE%%\\pt-release-keys)")
a = p.parse_args()
if a.linux_only and not (a.linux_setup and a.name):
    sys.exit("--linux-only needs --linux-setup and --name (the folder of the Windows run)")
if not re.fullmatch(r"\d+(\.\d+)*(-[0-9A-Za-z.]+)?", a.version):
    sys.exit(f"--version {a.version}: use a version like 1.0.0")
if a.legacy_update_manifest and a.version != "1.0.2":
    sys.exit("--legacy-update-manifest is only allowed for the 1.0.2 transition")
os.environ["PT_VERSION"] = a.version
SLOT = pathlib.Path(os.environ["PT_SLOT"]) if os.environ.get("PT_SLOT") else None


def build(target):
    """a build, 4 jobs"""
    argv = ["cmd", "/c", r"tools\build_pt.bat", "release", "release", target]
    env = dict(os.environ, CMAKE_BUILD_PARALLEL_LEVEL="4", NUMBER_OF_PROCESSORS="4")
    return [sys.executable, str(SLOT), "build", "--", *argv] if SLOT and SLOT.exists() else argv, env


a.out.mkdir(parents=True, exist_ok=True)
dest = a.dest / (a.name or datetime.datetime.now().strftime("%Y%m%d-%H%M"))
dest.mkdir(parents=True, exist_ok=True)
report = {"version": a.version, "dest": str(dest), "steps": []}
log = (a.out / "release.log").open("w", encoding="utf-8", errors="replace")


def run(name, argv, **kw):
    log.write(f"\n> {name}: {' '.join(map(str, argv))}\n")
    log.flush()
    r = subprocess.run([str(x) for x in argv], cwd=REPO, stdout=log, stderr=subprocess.STDOUT, **kw)
    report["steps"].append({"step": name, "exit": r.returncode})
    if r.returncode != 0:
        finish(1)
    return r


def finish(code):
    (a.out / "release.json").write_text(json.dumps(report, indent=2))
    log.close()
    sys.exit(code)


def newest_zip(folder: pathlib.Path) -> pathlib.Path:
    return max(folder.glob("pt-port-*.zip"), key=lambda z: z.stat().st_mtime)


# the Linux cross build (docs/linux.md): the same game target, built with tools/linux/cross_build.sh through the limiter
LINUX_BUILD = REPO / "build" / "linux-cross"


def build_linux(target):
    sh = shutil.which("sh") or r"C:\Program Files\Git\bin\sh.exe"
    argv = [sh, "tools/linux/cross_build.sh", target]
    # forward slashes: the sysroot path reaches pkg-config's output, which CMake parses (a backslash is an escape there)
    deps = pathlib.Path(os.environ.get("PT_DEPS") or BUILD / "_deps").as_posix()
    env = dict(os.environ, PT_LINUX_SYSROOT=a.linux_sysroot.as_posix(), PT_DEPS=deps)
    return [sys.executable, str(SLOT), "build", "--", *argv] if SLOT and SLOT.exists() else argv, env


def add_extractor(portable: pathlib.Path, extractor: pathlib.Path, source_zip: pathlib.Path, licence: pathlib.Path) -> None:
    """The PKG extraction helper in a portable zip under extractor/, as the setup's payload installs it (prepare_native_installer.py):
    the game's first-run screen extracts a chosen PKG with it (src/game/first_run.h), in the portable game as in the installed one."""
    import zipfile
    with zipfile.ZipFile(portable) as z:
        root = pathlib.PurePosixPath(z.namelist()[0]).parts[0]
        if any(name.startswith(f"{root}/extractor/") for name in z.namelist()):
            return
    files = {f"extractor/{f.relative_to(extractor).as_posix()}": f for f in sorted(extractor.rglob("*")) if f.is_file() and f.suffix.lower() != ".pdb"}
    files["extractor/LibOrbisPkg-corresponding-source.zip"] = source_zip
    files["extractor/LICENSE-LibOrbisPkg.txt"] = licence
    with zipfile.ZipFile(portable, "a", zipfile.ZIP_DEFLATED) as z:
        for name, file in files.items():
            info = zipfile.ZipInfo.from_file(file, f"{root}/{name}")
            info.compress_type = zipfile.ZIP_DEFLATED
            if name == "extractor/PT.PkgExtract":
                info.create_system = 3  # Unix, so unzip keeps the executable bit of the Linux helper
                info.external_attr = 0o100755 << 16
            with open(file, "rb") as data:
                z.writestr(info, data.read())


def liborbis_source() -> pathlib.Path:
    """a private copy of the LGPL LibOrbisPkg source, patched: the source elsewhere is never changed"""
    liborbis = a.liborbis
    if not liborbis:
        for root in (REPO / "dump",):
            hits = sorted(root.glob("*/LibOrbisPkg*/LibOrbisPkg/PFS/PFSCReader.cs")) + sorted(root.glob("LibOrbisPkg*/LibOrbisPkg/PFS/PFSCReader.cs")) \
                if root.exists() else []
            if hits:
                liborbis = hits[0].parents[2]
                break
    report["liborbis"] = str(liborbis)
    if not liborbis or not (liborbis / "LibOrbisPkg.Core" / "LibOrbisPkg.Core.csproj").exists():
        report["installer"] = "skipped: LibOrbisPkg source not found (--liborbis)"
        finish(1)
    source = BUILD / "liborbis-src"
    if source.exists():
        shutil.rmtree(source)
    shutil.copytree(liborbis, source, ignore=shutil.ignore_patterns("bin", "obj", ".git"))
    csproj = source / "LibOrbisPkg.Core" / "LibOrbisPkg.Core.csproj"
    csproj.write_text(csproj.read_text(encoding="utf-8-sig").replace("netcoreapp3.0", "net10.0").replace("<LangVersion>7.3</LangVersion>", "<LangVersion>latest</LangVersion>")
                      .replace("<GenerateSerializationAssemblies>Auto</GenerateSerializationAssemblies>", "<GenerateSerializationAssemblies>Off</GenerateSerializationAssemblies>"),
                      encoding="utf-8")
    run("patch liborbis", [sys.executable, "tools/patch_liborbis_readers.py", source])
    return source


def publish_extractor(runtime_id: str) -> pathlib.Path:
    """the extraction helper published from the patched source for win-x64 or linux-x64, nothing prebuilt"""
    extractor = BUILD / ("extractor-win" if runtime_id == "win-x64" else "extractor-linux")
    if extractor.exists():
        shutil.rmtree(extractor)
    run(f"publish extractor {runtime_id}", ["dotnet", "publish", REPO / "installer" / "Extractor" / "Extractor.csproj", "-c", "Release", "-r",
                                            runtime_id, "--self-contained", "true", f"-p:LibOrbisSource={source}", "-o", extractor])
    return extractor


game_target = "pt_release"
package_dir = dest / "game"
report["files"] = []
if not a.linux_only:
    # tools/package.py refuses a build folder with a community unlock's files or a DLL the build does not make; said here before
    # the builds, not 15 minutes later
    sys.path.insert(0, str(REPO / "tools"))
    from package import check_build_folder
    problems = check_build_folder(BUILD) if BUILD.is_dir() else []
    if problems:
        report["error"] = "; ".join(problems)
        log.write("build folder refused:\n  " + "\n  ".join(problems) + "\n")
        print("build folder refused:\n  " + "\n  ".join(problems), file=sys.stderr)
        finish(1)
    # 1. the developer game (its post build steps bring the DLLs, fonts and shaders) and the release game
    # the release's cache values, set again whatever a test build left in build/release (Game+ on, every upscaler required,
    # the installer payload at its default place)
    release_cache = " ".join(["-DPT_GAMEPLUS=ON", "-DPT_UPSCALERS=ON", "-DPT_REQUIRE_UPSCALERS=ON",
                              f"-DPT_SETUP_PAYLOAD={(REPO / 'dump/installer-20261002/native/payload.bin').as_posix()}"])
    for index, target in enumerate(("pt", "pt_release")):
        argv, env = build(target)
        if index == 0:
            env["PT_CMAKE_ARGS"] = release_cache
        run(f"build {target}", argv, env=env)
    cache = (BUILD / "CMakeCache.txt").read_text(errors="replace")
    if "PT_GAMEPLUS:BOOL=ON" not in cache:
        report["error"] = "the release build has Game+ off"
        finish(1)
    version_header = (BUILD / "generated" / "pt_version.h").read_text()
    if f'PT_VERSION "{a.version}"' not in version_header:
        report["error"] = "the build did not take --version"
        finish(1)
    # 2. the portable folder and zip: the release game as game/
    run("package pt_release", [sys.executable, "tools/package.py", "--exe", BUILD / "pt_release.exe",
                                "--out", dest / "game"])
    runtime = newest_zip(package_dir)
    # 3. the native installer around that runtime
    source = liborbis_source()
    extractor = publish_extractor("win-x64")
    run("installer payload", [sys.executable, "tools/prepare_native_installer.py", "--runtime", runtime, "--extractor", extractor,
                              "--source", source])
    # the payload's file list, kept with the release for the signed update manifest (also for a later --linux-only run)
    payload_listing = REPO / "dump" / "installer-20261002" / "native" / "payload-manifest.json"
    if "pt-updater.exe" not in json.loads(payload_listing.read_text(encoding="utf-8")):
        report["error"] = "the Windows payload has no pt-updater.exe (the in-game update)"
        finish(1)
    shutil.copy2(payload_listing, dest / "windows-payload-manifest.json")
    # the setup target exists only when the payload did at configure time, and the version is read then: reconfigure, then build it
    os.utime(REPO / "CMakeLists.txt")
    argv, env = build("pt_setup")
    run("build pt_setup", argv, env=env)
    setup = BUILD / "pt_setup.exe"
    run("stamp pt_setup", [sys.executable, "tools/ci/stamp_integrity.py", setup])
    shutil.copy2(setup, dest / SETUP_NAME)
    report["installer"] = str(dest / SETUP_NAME)
    # the portable zip as a release file of its own (issue #8): the same runtime the installer carries, for an already
    # extracted CUSA01127 folder; its data folder is made next to pt.exe at the first start
    portable = dest / "P.T.PC.Port-portable-windows.zip"
    shutil.copy2(runtime, portable)
    add_extractor(portable, extractor, REPO / "dump" / "installer-20261002" / "native" / "extractor-source.zip", source / "LICENSE.txt")
    # a portable copy updates itself from this setup's signed list (docs/updates.md, "Portable copies"): the zip holds exactly the
    # payload's files, its pt-files.json included
    from portable_list import check as check_portable, rewrite_file_list
    rewrite_file_list(portable)
    if problems := check_portable(portable, dest / "windows-payload-manifest.json"):
        report["error"] = "the Windows portable zip differs from the setup's payload: " + "; ".join(problems)
        finish(1)
    report["portable"] = str(portable)
    report["files"] = [report["installer"], report["portable"]]
else:
    if not package_dir.is_dir() or not list(package_dir.glob("pt-port-*.zip")):
        report["error"] = f"--linux-only: no Windows package under {package_dir}"
        finish(1)
    source = liborbis_source()
    report["installer"] = str(dest / SETUP_NAME)
    report["files"] = [report["installer"], str(dest / "P.T.PC.Port-portable-windows.zip")]
# 4. the Linux setup (docs/installer.md, Linux): the cross build of the game and the setup, the portable zip, the helper for
# linux-x64, the payload and the stamped setup
if a.linux_setup:
    os.utime(REPO / "CMakeLists.txt")  # the version is read at configure time
    # pt first: its post build steps and the all target bring the fonts, the shaders and the voice runtime the package ships
    for target in ("pt", game_target, "pt_setup_linux"):
        argv, env = build_linux(target)
        run(f"build linux {target}", argv, env=env)
    version_header = (LINUX_BUILD / "generated" / "pt_version.h").read_text()
    if f'PT_VERSION "{a.version}"' not in version_header:
        report["error"] = "the Linux build did not take --version"
        finish(1)
    linux = dest / "linux"
    if linux.exists():
        shutil.rmtree(linux)
    run("package linux", [sys.executable, "tools/package.py", "--build", LINUX_BUILD, "--exe", LINUX_BUILD / game_target,
                          "--out", linux / "runtime"])
    runtime = next((linux / "runtime").glob("pt-port-*.zip"))
    # the Linux portable zip as a release file, as the Windows one
    linux_portable = dest / "P.T.PC.Port-portable-linux.zip"
    shutil.copy2(runtime, linux_portable)
    report["files"].append(str(linux_portable))
    extractor = publish_extractor("linux-x64")
    run("linux payload", [sys.executable, "tools/prepare_native_installer.py", "--runtime", runtime, "--extractor", extractor, "--source", source,
                          "--out", linux / "payload"])
    add_extractor(linux_portable, extractor, linux / "payload" / "extractor-source.zip", source / "LICENSE.txt")
    from portable_list import check as check_portable, rewrite_file_list
    rewrite_file_list(linux_portable)
    if problems := check_portable(linux_portable, linux / "payload" / "payload-manifest.json"):
        report["error"] = "the Linux portable zip differs from the setup's payload: " + "; ".join(problems)
        finish(1)
    linux_setup = dest / a.linux_setup
    linux_setup.unlink(missing_ok=True)
    run("attach linux payload", [sys.executable, "tools/linux/attach_payload.py", "--setup", LINUX_BUILD / "pt_setup_linux", "--payload",
                                 linux / "payload" / "payload.bin", "--out", linux_setup])
    report["linux_installer"] = str(linux_setup)
    report["files"].append(str(linux_setup))
# the signed update manifest of the in-game update (docs/updates.md): every package of this release folder
sys.path.insert(0, str(REPO / "tools" / "ci"))
import release_signing  # noqa: E402
packages, listings = {}, {}
if (dest / SETUP_NAME).is_file() and (dest / "windows-payload-manifest.json").is_file():
    packages["windows"], listings["windows"] = dest / SETUP_NAME, dest / "windows-payload-manifest.json"
if a.linux_setup and a.linux_setup == "P.T.PC.Port.Setup-linux" and (dest / a.linux_setup).is_file():
    linux_listing = dest / "linux" / "payload" / "payload-manifest.json"
    if "pt-updater" not in json.loads(linux_listing.read_text(encoding="utf-8")):
        report["error"] = "the Linux payload has no pt-updater (the in-game update)"
        finish(1)
    packages["linux"], listings["linux"] = dest / a.linux_setup, linux_listing
if packages:
    keys = a.signing_keys or release_signing.DEFAULT_KEYS
    # signed and embedded in every setup (a later --linux-only run embeds it again, for both setups); no file of its own
    data = release_signing.embed_signed(a.version, packages, listings, release_signing.release_seed(keys))
    report["update_manifest"] = f"embedded in {', '.join(p.name for p in packages.values())} ({len(data)} bytes)"
    for leftover in ("pt-update-manifest.json", "pt-update-manifest.json.sig"):
        (dest / leftover).unlink(missing_ok=True)
# GitHub release metadata supplies updates. Only platform packages are published.
if a.legacy_update_manifest:
    from legacy_update_manifest import write_manifest
    report["manifest"] = str(write_manifest(dest, a.version, a.notes, a.linux_setup or ""))
    report["files"].append(report["manifest"])
else:
    (dest / "latest.json").unlink(missing_ok=True)
report["release_page"] = f"{GITHUB_REPO}/releases/tag/v{a.version}"
report["notes"] = a.notes
finish(0)
