from pathlib import Path
from shutil import copyfile
from zipfile import ZIP_DEFLATED, ZipFile

root = Path(__file__).resolve().parent
stage = root / "build" / "package"
batch_names = ("原神.快速配置.bat", "星布谷地.快速配置.bat")
files = ("HoYoFPSUnlocker.exe", "GenshinImpact.FPSUnlocker.dll", "Config.json",
         "PetitPlanet.FPSUnlocker.dll", "LICENSE", *batch_names)
copyfile(root / "pack" / "Config.json", stage / "Config.json")
for batch_name in batch_names:
    batch = (root / "pack" / batch_name).read_text(encoding="ascii").splitlines()
    (stage / batch_name).write_bytes(("\r\n".join(batch) + "\r\n").encode("ascii"))
copyfile(root / "LICENSE", stage / "LICENSE")


def pack(output, entries):
    tmp = output.with_suffix(".zip.tmp")
    with ZipFile(tmp, "w", ZIP_DEFLATED, compresslevel=9) as archive:
        for name, path in entries.items():
            archive.write(path, name)
    with ZipFile(tmp) as archive:
        if archive.testzip() or archive.namelist() != list(entries):
            raise RuntimeError("ZIP verification failed")
        for name, path in entries.items():
            if archive.read(name) != path.read_bytes():
                raise RuntimeError(f"Unexpected contents of {name}")
    tmp.replace(output)
    print(output)


pack(root / "HoYoFPSUnlocker-win-x64.zip", {name: stage / name for name in files})
sources = [root / name for name in ("README.md", "LICENSE", ".gitignore", ".gitattributes", "build.cmd", "package_zip.py")]
for folder in ("licenses", "src", "pack", "tests"):
    sources.extend(sorted(p for p in (root / folder).rglob("*")
                          if p.is_file() and "__pycache__" not in p.parts))
pack(root / "HoYoFPSUnlocker-source.zip",
     {"HoYoFPSUnlocker/" + p.relative_to(root).as_posix(): p for p in sources})
