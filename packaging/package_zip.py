import json
import re
from pathlib import Path
from shutil import copyfile
from zipfile import ZIP_DEFLATED, ZipFile

packaging = Path(__file__).resolve().parent
root = packaging.parent
runtime = packaging / "runtime"
stage = root / "build" / "package"
# Check the public version before publishing an archive under that name.
resources = (root / "src/resources/licenses.rc").read_text(encoding="utf-8")
caption = (root / "src/ui/settings.rc").read_text(encoding="utf-8")
versions = re.findall(r'VALUE "(?:File|Product)Version", "([^"]+)"', resources)
if len(versions) != 2 or versions[0] != versions[1] or f'CAPTION "HoYoFPSUnlocker {versions[0]}"' not in caption:
    raise ValueError("Inconsistent executable and window versions")
version = versions[0]
if not re.fullmatch(r"\d+\.\d+\.\d+( Beta [1-9]\d*)?", version):
    raise ValueError(f"Unexpected version: {version}")
release, _, beta = version.partition(" Beta ")
numeric = release.replace(".", ",") + "," + (beta or "0")
flags = "VS_FF_PRERELEASE" if beta else "0"
for prop, value in (("FILEVERSION", numeric), ("PRODUCTVERSION", numeric), ("FILEFLAGS", flags)):
    if not re.search(rf"^\s*{prop}\s+{value}\s*$", resources, re.MULTILINE):
        raise ValueError(f"Expected {prop} {value} for {version}")
archive_version = version.replace(" Beta ", "-beta.")

files = ("HoYoFPSUnlocker.exe", "Config.json", "自动配置并生成快捷方式.bat")
module = (root / "build/obj/GenshinImpact.FPSUnlocker.dll").read_bytes()
if not module or module not in (stage / files[0]).read_bytes():
    raise ValueError("Embedded Genshin component differs from the build output")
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
    root / "dist" / f"HoYoFPSUnlocker-{archive_version}-win-x64.zip",
    {f"HoYoFPSUnlocker/{name}": stage / name for name in files},
)
