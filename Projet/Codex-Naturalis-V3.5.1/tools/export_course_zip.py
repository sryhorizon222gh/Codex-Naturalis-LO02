"""Validate and stage the LO02 sources for Projet.zip."""
from __future__ import annotations

import argparse
import shutil
import stat
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
INCLUDE_DIRS = ("src", "tests", "tools")
INCLUDE_FILES = (
    ".gitignore", "CMakeLists.txt", "README.md", "README.zh-CN.md", "README.fr.md",
    "ALGORITHMS.md", "progress.md",
)
FORBIDDEN_EXT = {
    ".exe", ".dll", ".obj", ".o", ".a", ".lib", ".so", ".dylib", ".zip", ".pyc",
    ".pdb", ".out", ".exp", ".ilk", ".gz", ".7z", ".rar",
}
BINARY_HEADERS = (
    b"\x7fELF", b"\xcf\xfa\xed\xfe", b"\xce\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"MZ",
)


def collect() -> list[Path]:
    items = [ROOT / name for name in INCLUDE_FILES]
    for name in INCLUDE_DIRS:
        for path in sorted((ROOT / name).rglob("*")):
            if "__pycache__" in path.relative_to(ROOT).parts or path.name == ".DS_Store":
                continue
            if path.is_file():
                items.append(path)
    for path in items:
        suffix = path.suffix.lower()
        executable = path.stat().st_mode & stat.S_IXUSR and suffix not in {".py", ".sh"}
        with path.open("rb") as stream:
            header = stream.read(4)
        if suffix in FORBIDDEN_EXT or executable or header.startswith(BINARY_HEADERS):
            raise RuntimeError(f"Forbidden binary inside source tree: {path}")
        if path.is_symlink() or ROOT not in path.resolve().parents:
            raise RuntimeError(f"Unexpected source link: {path}")
    return items


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--output", type=Path, default=ROOT / "Projet" / "Codex-Naturalis-V3.5.1")
    args = parser.parse_args()
    try:
        files = collect()
    except RuntimeError as error:
        parser.error(str(error))
    total_mb = sum(p.stat().st_size for p in files) / (1024 * 1024)
    print(f"Clean course source tree: {len(files)} files, {total_mb:.2f} MB, 0 forbidden binaries.")
    if args.dry_run:
        return
    out = args.output.resolve()
    if out.exists() and (not out.is_dir() or any(out.iterdir())):
        parser.error("Choose a new or empty output directory.")
    for src in files:
        dst = out / src.relative_to(ROOT)
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
    print(f"Exported to: {out}")


if __name__ == "__main__":
    main()
