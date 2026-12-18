"""Assemble a Windows x64 playtest from the Release build, using an allowlist."""
from pathlib import Path
from shutil import copy2
from zipfile import ZipFile, ZIP_DEFLATED
import hashlib

root = Path(__file__).resolve().parent
build = root / "build-v2"
name = "Codex-Naturalis-V2.0-win64"
out = root / "dist" / name
archive = out.with_name(name + ".zip")
files = {Path(item): build / item for item in (
    "canopy_gui.exe", "canopy_transects.exe", "Qt6Core.dll", "Qt6Gui.dll", "Qt6Widgets.dll",
    "libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll",
    "platforms/qwindows.dll", "imageformats/qjpeg.dll",
)}
docs = root / "distribution"
files.update({p.relative_to(docs): p for p in docs.rglob("*.txt")})
if "CMAKE_BUILD_TYPE:STRING=Release" not in (build / "CMakeCache.txt").read_text(encoding="utf8"):
    raise RuntimeError("A Release build is required.")
for key in ("快速指南.txt", "licenses/NOTICE.txt", "licenses/LGPL-3.0-only.txt"):
    if Path(key) not in files:
        raise FileNotFoundError(key)
for path in out.rglob("*"):
    if path.is_file() and path.relative_to(out) not in files:
        raise RuntimeError(f"Unexpected file in package directory: {path}")
for relative, source in files.items():
    dest = out / relative
    dest.parent.mkdir(parents=True, exist_ok=True)
    copy2(source, dest)
with ZipFile(archive, "w", ZIP_DEFLATED, compresslevel=9) as z:
    for relative in sorted(files):
        z.write(out / relative, Path(name) / relative)
with ZipFile(archive) as z:
    if z.testzip() is not None or len(z.namelist()) != len(files):
        raise RuntimeError("ZIP verification failed")
digest = hashlib.sha256(archive.read_bytes()).hexdigest()
archive.with_suffix(".zip.sha256").write_text(f"{digest}  {archive.name}\n", encoding="ascii")
print(len(files), archive.stat().st_size, digest)
