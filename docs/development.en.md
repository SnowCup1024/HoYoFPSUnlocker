# Developer guide

[Project overview](README.en.md) · [简体中文](development.md)

All paths below are relative to the repository root.

## Source layout

| Directory | Contents |
| --- | --- |
| `src/app/` | Entry point, launch requests, game sessions, tray menu and Windows notifications |
| `src/core/` | Game metadata, configuration, installation detection, shortcuts and logging |
| `src/fps/` | Game FPS modules, registry-based frame rate settings and display refresh rate detection |
| `src/ui/` | Settings window, control resources, layout, drawing, input and confirmation screens |
| `src/resources/` | App icon, version details and embedded license resources |

## Notifications and configuration

[notifications.h](../src/app/notifications.h) pairs each Windows notification in Simplified Chinese with its English translation. [app.cpp](../src/app/app.cpp) determines when to send each notification. The BetterGI tray tooltip and Windows notification share the same message.

Auto setup handles both regions of *Genshin Impact* and *Petit Planet*. It fills missing or invalid fields with defaults and preserves valid settings. If the JSON cannot be parsed, auto setup backs up the original as `Config.json.invalid-<number>.bak` in the same directory before creating a new configuration.

## Build and test

Install the Visual Studio x64 C++ toolchain, the Windows SDK with C++/WinRT, and Python 3. Run `build.cmd` from the repository root to create `dist/HoYoFPSUnlocker-<version>-win-x64.zip`. Intermediate files go into `build/`.

`packaging/package_zip.py` copies the default configuration and the auto setup script from `packaging/runtime/` into the package alongside the executable. The application reads and writes the `Config.json` next to the executable.

The executable links the Petit Planet module directly. It checks window drawing readiness before the first adjustment. The build embeds the Genshin Impact DLL from `build/obj/`. At launch, the tool creates a temporary file, compares it byte for byte with the embedded resource, blocks writes and deletion during use, and attempts cleanup when the session ends.

The controller uses one 1,000 ms timer for process detection and FPS checks. After the initial adjustment, each worker waits on its own auto-reset event. It restores the launch target only when the limit differs. Shutdown wakes waiting workers.

The build uses the system Universal C Runtime (UCRT) and statically links the C++ standard library and compiler runtime. The application and offline tests link against the same `settings.lib`. The library is only needed at build time.

### Offline tests

Run `build.cmd test` to compile the UI, resources and [offline tests](../tests/offline_test.cpp) into `build/tests/`. This command skips the application executable, the game DLL and release ZIP. If the source has not changed, run `build\tests\offline.exe` directly to repeat the tests.

Tests are grouped by feature and use temporary installations, a private registry hive and a temporary shortcut directory. UI checks cover keyboard navigation, region and language switching, frame rate input and canceling changes. To inspect hover colors, focus indicators or layout at different display scales, run an existing build with `HoYoFPSUnlocker.exe -test.debug`.

### Build directories

| Directory | Purpose |
| --- | --- |
| `build/obj/` | Compiler and linker output |
| `build/package/` | Current executable, default configuration and batch script |
| `build/tests/` | Offline test executable, intermediate files and temporary fixtures |
| `build/temp/YYYY-MM-DD/` | Temporary verification scripts, screenshots and isolated test data |

The first three directories reuse filenames across versions. Run `build.cmd temp` to create and print today's temporary directory. Move anything you want to keep outside the temporary directory.

Regular and test builds check for expired directories before compiling. Run `build.cmd clean` to perform the same cleanup without compiling. Cleanup only removes date-named directories under `build/temp/` that contain a `.hoyofps-temp` marker and have had no changes anywhere in the directory tree for at least seven days. It skips trees containing symbolic links, junctions or other reparse points. It leaves the current package, test executable and `dist/` intact.
