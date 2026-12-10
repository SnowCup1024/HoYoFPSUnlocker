"""Smoke-test the exact ZIP in passive mode using one inert installation fixture."""
import ctypes
from ctypes import wintypes
import json
from pathlib import Path
import subprocess
import tempfile
import time
from zipfile import ZipFile

root = Path(__file__).resolve().parents[1]
user = ctypes.WinDLL("user32", use_last_error=True)
user.FindWindowW.argtypes = (wintypes.LPCWSTR, wintypes.LPCWSTR)
user.FindWindowW.restype = wintypes.HWND
user.GetWindowThreadProcessId.argtypes = (wintypes.HWND, ctypes.POINTER(wintypes.DWORD))
user.PostMessageW.argtypes = (wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM)
user.SendMessageTimeoutW.argtypes = (wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM,
                                     wintypes.UINT, wintypes.UINT, ctypes.POINTER(ctypes.c_size_t))

cls = "HoYoFPSUnlocker.8cebf48d.Tray.v1"
if user.FindWindowW(cls, None):
    raise RuntimeError("A real copy is already running. Test did not interact with it.")

with tempfile.TemporaryDirectory(dir=root / "build", prefix="offline smoke ") as folder:
    folder = Path(folder)
    with ZipFile(root / "HoYoFPSUnlocker-win-x64.zip") as archive:
        assert archive.testzip() is None
        archive.extractall(folder)
    exe = folder / "HoYoFPSUnlocker.exe"
    cfg = json.loads((folder / "Config.json").read_text(encoding="utf-8"))
    assert cfg == {g: {"path": "", "fps": 0} for g in ("genshinImpact", "petitplanet")}
    assert subprocess.run([exe, "-invalid"], timeout=6).returncode == 1
    assert subprocess.run([exe, "-genshinImpact", "-petitplanet"], timeout=6).returncode == 1
    assert subprocess.run([exe, "--session", "invalid", "0", "0"], timeout=6).returncode == 1
    print("PASS packaged defaults and argument validation", flush=True)
    # A single valid installation keeps the tray passive. Never send launch commands.
    game = folder / "Fixture" / "YuanShen.exe"
    game.parent.mkdir()
    game.touch()
    (game.parent / "YuanShen_Data").mkdir()
    cfg["genshinImpact"]["path"] = str(game)
    (folder / "Config.json").write_text(json.dumps(cfg), encoding="utf-8")
    proc = subprocess.Popen([exe])
    window = None
    try:
        for _ in range(100):
            possible = user.FindWindowW(cls, None)
            owner = wintypes.DWORD()
            if possible:
                user.GetWindowThreadProcessId(possible, ctypes.byref(owner))
                if owner.value == proc.pid:
                    window = possible
                    break
            if proc.poll() is not None:
                raise RuntimeError(f"Host exited before initialization ({proc.returncode})")
            time.sleep(.05)
        assert window, "tray host window was not created"
        # Send the two left-click messages. The app should stay responsive.
        for click in (0x0202, 0x0203):
            result = ctypes.c_size_t()
            assert user.SendMessageTimeoutW(window, 0x8001, 1, click, 2, 1500, ctypes.byref(result))
            assert result.value == 0
        print("PASS hidden tray host and ignored left click/double-click", flush=True)
        assert subprocess.run([exe], timeout=6).returncode == 0
        assert proc.poll() is None and user.FindWindowW(cls, None) == window
        print("PASS second passive launch returns with one primary host", flush=True)
        assert user.PostMessageW(window, 0x0111, 104, 0)
        assert proc.wait(timeout=8) == 0
        print("PASS tray Exit terminates the host", flush=True)
        logs = sorted((folder / "log").glob("run-*.log"))
        assert any("托盘正在关闭" in log.read_text(encoding="utf-8") and
                   "程序退出" in log.read_text(encoding="utf-8") for log in logs)
        print("PASS runtime log beside the executable", flush=True)
    finally:
        if proc.poll() is None:
            proc.terminate()
            proc.wait(timeout=5)
