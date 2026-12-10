# HoYoFPSUnlocker

适用于 Windows x64 的帧率工具，支持原神国服和星布谷地国服。

## 快速配置

从 GitHub Releases 下载运行包，解压到固定目录，再双击已安装游戏对应的脚本。 [下载 Windows x64 运行包](https://github.com/SnowCup1024/HoYoFPSUnlocker/releases/latest/download/HoYoFPSUnlocker-win-x64.zip)

| 游戏 | 快速配置 | 启动参数 |
| --- | --- | --- |
| 原神国服 | `原神.快速配置.bat` | `-genshinImpact` |
| 星布谷地国服 | `星布谷地.快速配置.bat` | `-petitplanet` |

脚本读取对应游戏的国服安装位置，补全 `Config.json`，并用游戏图标创建带 `【FPS解锁】` 的桌面快捷方式。同名文件已存在时，从 ` (2)` 开始追加序号。

原神也可以在 `Config.json` 中填写国服 `YuanShen.exe` 的完整路径。星布谷地使用国服启动器登记的 `PetitPlanet.exe` 路径来确认客户端区域。国际服配置不会被接管。

用快捷方式可以直接启动游戏。双击 EXE 会监视已配置的游戏，两款都没有有效配置时会打开 JSON。右键托盘可启动游戏、编辑配置或退出工具。

## 帧率设置

默认 `"fps": 0`，跟随各游戏窗口所在显示器的当前刷新率，小数刷新率四舍五入。窗口出现前读取主显示器。若暂时无法读取，就沿用最近一次有效读数，首次读取失败时使用 60 FPS。固定帧率范围为原神 10–1000，星布谷地 1–1000。

## 运行日志

EXE 同目录的 `log/` 保存最近 10 次启动器运行的 UTF-8 文本日志。日志会即时写入，记录启动、目标帧率、帧率组件返回码、游戏退出码，以及 Windows 报告给启动器的未处理异常。系统强制终止进程时，日志可能只保留到最后一个已记录事件。

本工具发出的 Windows 通知会按时间追加到 `log/notifications.log`，包含通知标题和完整正文。该文件不参与运行日志轮换，会持续保留。

## 构建与验证

安装 Visual Studio x64 C++ 工具链、带 C++/WinRT 的 Windows SDK 和 Python 3。在源码目录运行 `build.cmd` 生成运行包和源码包，构建文件位于 `build/`。

运行 `build.cmd test` 可验证国服识别、配置、快捷方式、托盘菜单、刷新率和日志轮换。关闭正在运行的正式版后，可运行 `python tests/smoke.py` 从发布 ZIP 启动被动监视模式并检查日志。测试使用临时安装样本。

## 上游项目与致谢

- 原神模块借鉴了 34736384 的 `UnlockerStub`，并将帧率控制逻辑适配到本工具。 [34736384/genshin-fps-unlock](https://github.com/34736384/genshin-fps-unlock)
- 星布谷地模块的帧率定位与写入逻辑移植自 AizawaHikaru233 项目的 `Service/MemoryService.cs`。 [AizawaHikaru233/PetitPlanet_fps_unlock](https://github.com/AizawaHikaru233/PetitPlanet_fps_unlock)

感谢两位项目维护者及上游贡献者。

## 许可证

项目采用 MIT 许可证。运行包和仓库源码均附有 [LICENSE](LICENSE)，包含项目与上游的版权声明。 [原神上游许可证](licenses/Genshin.txt) · [星布谷地上游许可证](licenses/PetitPlanet.txt)
