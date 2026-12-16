import json
from pathlib import Path
from shutil import copyfile
from zipfile import ZIP_DEFLATED, ZipFile

packaging = Path(__file__).resolve().parent
root = packaging.parent
runtime = packaging / "runtime"
stage = root / "build" / "package"
files = ("HoYoFPSUnlocker.exe", "GenshinImpact.FPSUnlocker.dll", "Config.json",
         "PetitPlanet.FPSUnlocker.dll", "自动配置并生成快捷方式.bat")
with (runtime / "Config.json").open(encoding="utf-8-sig") as data:
    if not isinstance(json.load(data), dict):
        raise ValueError("Config.json must contain a JSON object")
for name in ("Config.json", "自动配置并生成快捷方式.bat"):
    copyfile(runtime / name, stage / name)


def pack(output, entries):
    output.parent.mkdir(parents=True, exist_ok=True)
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


pack(
    root / "dist" / "HoYoFPSUnlocker-2.0.2-beta.5-win-x64.zip",
    {f"HoYoFPSUnlocker/{name}": stage / name for name in files},
)
