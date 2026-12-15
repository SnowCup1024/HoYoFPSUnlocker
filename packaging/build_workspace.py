"""Manage local build outputs. Only marked daily scratch directories expire."""
from datetime import date, timedelta
from pathlib import Path
import shutil
import stat
import sys

BUILD = Path(__file__).resolve().parents[1] / "build"
MARKER = ".hoyofps-temp"
KEEP_DAYS = 7


def linked(info):
    return stat.S_ISLNK(info.st_mode) or bool(
        getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT
    )


def directory(path):
    path.mkdir(exist_ok=True)
    if linked(path.lstat()) or not path.is_dir():
        raise SystemExit(f"Expected a local directory: {path}")
    return path


def expired_tree(path, cutoff):
    info = path.lstat()
    if linked(info) or info.st_mtime > cutoff:
        return False
    if stat.S_ISDIR(info.st_mode):
        return all(expired_tree(child, cutoff) for child in path.iterdir())
    return stat.S_ISREG(info.st_mode)


def clean(temp):
    from time import time
    cutoff = time() - timedelta(days=KEEP_DAYS).total_seconds()
    for folder in temp.iterdir():
        try:
            day = date.fromisoformat(folder.name)
        except ValueError:
            continue
        if day.isoformat() != folder.name or day > date.today() - timedelta(days=KEEP_DAYS):
            continue
        try:
            if not expired_tree(folder, cutoff) or not (folder / MARKER).is_file():
                continue
            if folder.resolve().parent != temp:
                continue
            shutil.rmtree(folder)
            print(f"Removed expired preview data: {folder}")
        except OSError as error:
            print(f"Skipped {folder}: {error}", file=sys.stderr)


def main(action):
    directory(BUILD)
    temp = directory(BUILD / "temp")
    if action == "temp":
        folder = temp / date.today().isoformat()
        if not folder.exists():
            folder.mkdir()
            (folder / MARKER).touch()
        if linked(folder.lstat()) or not (folder / MARKER).is_file():
            raise SystemExit(f"Unmanaged temporary directory: {folder}")
        print(folder)
    elif action in ("prepare", "clean"):
        if action == "prepare":
            for name in ("obj", "package", "tests"):
                directory(BUILD / name)
        clean(temp)
    else:
        raise SystemExit("Expected prepare, temp or clean")


if __name__ == "__main__":
    main(sys.argv[1])
