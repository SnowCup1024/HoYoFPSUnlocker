# HoYoFPSUnlocker

适用于 Windows x64 的二次元游戏帧率解锁工具。
## 快速配置

解压运行包，进入 HoYoFPSUnlocker 文件夹并双击 `HoYoFPSUnlocker.exe`。程序在后台运行。右键托盘图标选择「设置」打开窗口。国服和国际服标签页只显示已验证安装的游戏，可调整目标帧率、启动游戏或创建桌面快捷方式。配置改动会自动写入 `Config.json`。安装新游戏后可点击「重新检测」，也可通过「选择游戏」手动定位程序。设置窗口采用浅色界面，支持高 DPI 显示。

解压后双击 `自动配置并生成快捷方式.bat`。脚本只读取安装登记，自动为检测到的游戏填写配置路径并创建桌面快捷方式。窗口会显示执行结果，失败详情可查看 `log/`。

| 游戏 | 国服启动参数 | 国际服启动参数 |
| --- | --- | --- |
| 原神 | `-genshinImpact` | `-genshinImpactGlobal` |
| 星布谷地 | `-petitplanet` | `-petitplanetGlobal` |
| 崩坏：星穹铁道 | `-honkaiStarRail` | `-honkaiStarRailGlobal` |
| 崩坏3 | `-honkaiImpact3rd` | `-honkaiImpact3rdGlobal` |

对应地区的米哈游启动器或 HoYoPlay 会提供安装路径。也可以手动浏览选择游戏程序。星布谷地、崩坏：星穹铁道和崩坏3的国服与国际服 EXE 同名，工具会用启动器登记或安装目录中的游戏标识核对地区。崩坏3国际服对应 HoYoPlay 的 `bh3_global` 客户端。

托盘启动项和快捷方式用简体中文游戏名标识国服，用英文游戏名标识国际服。快捷方式使用游戏图标，并带有 `【FPS解锁】` 后缀。同名文件已存在时，从 ` (2)` 开始追加序号。已有的国服快捷方式和 `Config.json` 可以继续使用。关闭设置窗口后程序留在托盘。右键托盘可启动已配置的游戏、打开设置或退出。

## 帧率设置

| 游戏 | 默认 | 可选帧率 |
| --- | --- | --- |
| 原神 | 120 FPS | 60–480 FPS，也可跟随刷新率 |
| 星布谷地 | 跟随刷新率 | 60–480 FPS |
| 崩坏：星穹铁道 | 120 FPS | 使用加减按钮在 30、60、120 FPS 间切换 |
| 崩坏3 | 跟随刷新率 | 60–480 FPS，战斗内外使用同一个值 |

跟随刷新率时，原神和星布谷地读取游戏窗口所在显示器，崩坏3读取启动前的主显示器。读数限制在 60–480 FPS 内。原神旧配置里的零值会迁移到 120 FPS，已有固定帧率按新范围调整。手动填写时，低于 60 FPS 会按 60 FPS 生效，高于 480 FPS 会按 480 FPS 生效，完成输入后显示对应边界值。

从本工具启动崩坏：星穹铁道或崩坏3时，会弹窗确认是否修改当前用户注册表中的目标帧率。选择「是」会写入设置并启动，选择「否」会使用游戏现有设置启动，选择「取消」会返回。已在运行的客户端需要退出再启动。首次缺少画质设置时，可以在游戏中调整并保存一次画质设置后退出。

## 运行日志

EXE 同目录的 `log/` 保存最近 10 次启动器运行的 UTF-8 文本日志。日志会即时写入，记录启动、目标帧率、帧率组件返回码、游戏退出码，以及 Windows 报告给启动器的未处理异常。系统强制终止进程时，日志可能只保留到最后一个已记录事件。

本工具发出的 Windows 通知会按时间追加到 `log/notifications.log`，包含通知标题和完整正文。该文件不参与运行日志轮换，会持续保留。

## 构建与验证

安装 Visual Studio x64 C++ 工具链、带 C++/WinRT 的 Windows SDK 和 Python 3。在源码目录运行 `build.cmd` 生成 `dist/HoYoFPSUnlocker-1.2.2-win-x64.zip`，构建文件位于 `build/`。

运行 `build.cmd test` 可验证安装识别、配置迁移、快捷方式、双语界面、注册表帧率设置和日志轮换。测试使用临时安装样本。

## 上游项目与致谢

- 原神模块借鉴了 34736384 的 `UnlockerStub`，并将帧率控制逻辑适配到本工具。 [34736384/genshin-fps-unlock](https://github.com/34736384/genshin-fps-unlock)
- 星布谷地模块的帧率定位与写入逻辑移植自 AizawaHikaru233 项目的 `Service/MemoryService.cs`。 [AizawaHikaru233/PetitPlanet_fps_unlock](https://github.com/AizawaHikaru233/PetitPlanet_fps_unlock)
- 崩坏：星穹铁道的注册表位置及帧率字段参考了双服公开实现和 PCGamingWiki。 [StarRailUnlock120](https://github.com/EtherealAO/StarRailUnlock120/blob/master/Program.cs) · [PCGamingWiki](https://www.pcgamingwiki.com/wiki/Honkai%3A_Star_Rail#High_frame_rate)
- 崩坏3的注册表格式和两个帧率字段参考了公开的国服教程及 Collapse Launcher 的设置定义。 [国服设置教程](https://www.bilibili.com/opus/296020364496028412) · [CollapseLauncher/Collapse](https://github.com/CollapseLauncher/Collapse)

感谢两位项目维护者及上游贡献者。

## 许可证

项目采用 MIT 许可证。仓库保留 [LICENSE](LICENSE) 和上游版权声明，许可文本也嵌入在 EXE 和 DLL 的资源中。 [原神上游许可证](licenses/Genshin.txt) · [星布谷地上游许可证](licenses/PetitPlanet.txt)
