"""Prepare or inspect a clean LO02 source directory for Chaoxing Projet.zip submission.

Excludes build directories, build-sdk, dist, screenshots, executables, object files, and archives.
Usage:
    python tools/export_course_zip.py --dry-run
    python tools/export_course_zip.py --output Projet/Codex-Naturalis-V2.0
"""
from __future__ import annotations

import argparse
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
INCLUDE_DIRS = ("src", "tests", "assets", "balance", "third_party", "distribution", "tools")
INCLUDE_FILES = (
    ".gitignore", "CMakeLists.txt", "package.py", "Portable.cs", "portable.ps1",
    "Readme.md", "update.md", "源码核对索引.md", "玩法差异与验收.md",
)
FORBIDDEN_EXT = {".exe", ".dll", ".obj", ".o", ".a", ".lib", ".so", ".dylib", ".zip", ".pyc", ".pdb"}


def collect() -> list[Path]:
    items: list[Path] = []
    for name in INCLUDE_FILES:
        p = ROOT / name
        if p.is_file():
            items.append(p)
    for d in INCLUDE_DIRS:
        base = ROOT / d
        if not base.is_dir():
            continue
        for p in sorted(base.rglob("*")):
            if not p.is_file():
                continue
            if "__pycache__" in p.parts:
                continue
            if p.suffix.lower() in FORBIDDEN_EXT:
                raise RuntimeError(f"Forbidden binary inside source tree: {p}")
            items.append(p)
    return items


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--output", type=Path, default=ROOT / "Projet" / "Codex-Naturalis-V2.0")
    args = ap.parse_args()

    files = collect()
    total_mb = sum(p.stat().st_size for p in files) / (1024 * 1024)
    print(f"Clean course source tree: {len(files)} files, {total_mb:.2f} MB, 0 forbidden binaries.")
    if args.dry_run:
        return
    out: Path = args.output
    if out.exists():
        shutil.rmtree(out)
    for src in files:
        dst = out / src.relative_to(ROOT)
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
    print(f"Exported to: {out}")


if __name__ == "__main__":
    main()
