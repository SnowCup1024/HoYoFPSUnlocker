<h1 align="center">HoYoFPSUnlocker</h1>

<p align="center">在 Windows 上为《原神》《星布谷地》《崩坏：星穹铁道》和《崩坏3》分别设置帧率。</p>

<p align="center">
  <a href="https://github.com/SnowCup1024/HoYoFPSUnlocker/releases/latest"><strong>下载最新正式版</strong></a> ·
  <a href="https://github.com/SnowCup1024/HoYoFPSUnlocker/releases">更新记录</a> ·
  <a href="https://github.com/SnowCup1024/HoYoFPSUnlocker/issues">反馈问题</a> ·
  <a href="docs/development.md">开发指南</a> ·
  <a href="docs/README.en.md">English</a>
</p>

<p align="center">
  <img src="docs/settings.svg" width="720" alt="国服设置页，《原神》设为 120 FPS，《星布谷地》跟随屏幕刷新率，《崩坏：星穹铁道》和《崩坏3》并排显示">
</p>

## 支持游戏与帧率

| 游戏 | 初始设置 | 可选帧率 |
| --- | --- | --- |
| 《原神》 · 《Genshin Impact》 | 120 FPS | 60–480 FPS 或跟随屏幕刷新率 |
| 《星布谷地》 · 《Petit Planet》 | 跟随屏幕刷新率 | 60–480 FPS 或跟随屏幕刷新率 |
| 《崩坏：星穹铁道》 · 《Honkai: Star Rail》 | 读取游戏当前设置 | 30、60、120 FPS |
| 《崩坏3》 · 《Honkai Impact 3rd》 | 读取游戏当前设置 | 30、60、120、240、360、480 FPS |

## 使用须知

HoYoFPSUnlocker 是第三方工具，使用前请阅读相应游戏的服务条款。

- 《原神》只在启动时调整一次内存中的帧率上限。《星布谷地》启动后，工具每秒检查一次帧率上限，若游戏重置了上限，工具会恢复启动时的目标值。请在游玩《星布谷地》时保持工具运行。
- 《崩坏：星穹铁道》和《崩坏3》的帧率设置保存在注册表中，工具会在你确认后写入新值。

## 快速开始

1. 从 [Releases](https://github.com/SnowCup1024/HoYoFPSUnlocker/releases/latest) 下载文件名以 `-win-x64.zip` 结尾的运行包，完整解压到固定文件夹。
2. 双击 `HoYoFPSUnlocker.exe`，工具会在系统托盘中运行。右键单击托盘图标，选择「设置」打开窗口。
3. 选择游戏所在的区服。「国服」与「国际服」的设置相互独立，需要分别配置。

### 《原神》和《星布谷地》

点击「自动配置」并确认，工具会为检测到的已安装游戏填写路径并创建桌面快捷方式，同时保留已有的帧率设置。要单独为某款游戏创建快捷方式，点击游戏旁的「更多」。

点击 − 或 + 可在 60、120、240、360、480 FPS 五档之间切换，也可以直接输入 60–480 之间的任意整数。开启「跟随刷新率」后，工具在游戏启动时读取游戏窗口所在显示器的刷新率。游戏运行期间，切换显示器或修改设置都不会改变本次帧率上限。修改设置后，Windows 会提示你下次启动游戏时生效。

《原神》的「更多」菜单中默认开启「BetterGI 兼容模式」。请先运行本工具，再用 BetterGI 的截图器启动游戏。启动时识别到截图器遮罩，游戏将以 60 FPS 运行，游戏名旁会显示「60 FPS · BetterGI」。中途停止截图器仍保持 60 FPS。若解锁后才识别到截图器，工具只会发送一次 Windows 通知。

点击「启动游戏」，或双击工具生成的桌面快捷方式。快捷方式名称默认带有【FPS解锁】，重命名后仍可使用。关闭设置窗口后工具会留在托盘。

### 《崩坏：星穹铁道》和《崩坏3》

点击帧率旁的 − 或 +，核对注册表路径和修改前后的数值，点击「确认」，新设置将在下次启动游戏时生效。

《崩坏3》的局内与局外帧率不同时，界面会分别显示两个数值。例如，`60/30` 表示局内 60 FPS、局外 30 FPS。使用工具修改后，局外与局内的帧率上限会同时更新为确认页显示的目标值。

这两款游戏直接从注册表读取帧率设置，运行时无需经过工具，也无需让工具常驻后台。

## 常见问题

<details>
<summary>为什么列表里没有我的游戏？</summary>

请先确认官方启动器能识别已安装的游戏。使用「米哈游启动器」时，选择「国服」。使用「HoYoPlay」时，选择「国际服」。若列表中仍未显示游戏，点击「重新检测」。

《原神》和《星布谷地》还可以通过「选择游戏」手动指定游戏的 EXE 文件。

</details>

<details>
<summary>读不到《崩坏：星穹铁道》或《崩坏3》的帧率怎么办？</summary>

先在游戏内保存一次画质设置，退出游戏后回到工具，点击「重新检测」。点击注册表路径可在注册表编辑器中打开对应项。

</details>

<details>
<summary>升级时怎么保留设置和快捷方式？</summary>

升级到 2.0.3 Beta 2 及后续版本时，从托盘退出旧版，只需用新版 `HoYoFPSUnlocker.exe` 替换原文件，保留 `Config.json`。原先生成的快捷方式可继续使用，旧版的两个游戏 DLL 可以删除。

</details>

<details>
<summary>如何从命令行启动游戏或预览界面？</summary>

在工具目录打开 PowerShell，运行 `.\HoYoFPSUnlocker.exe -genshinImpact` 即可启动国服《原神》。其他游戏和区服的启动参数见下表。

| 游戏 | 国服 | 国际服 |
| --- | --- | --- |
| 《原神》 | `-genshinImpact` | `-genshinImpactGlobal` |
| 《星布谷地》 | `-petitplanet` | `-petitplanetGlobal` |

运行 `.\HoYoFPSUnlocker.exe -test.debug` 可在独立窗口中预览所有游戏的设置。预览使用模拟数据，关闭窗口后会丢弃所有改动。

</details>

<details>
<summary>遇到问题时，怎么提供日志？</summary>

请在 [Issues](https://github.com/SnowCup1024/HoYoFPSUnlocker/issues) 中注明工具版本、游戏和区服、问题发生时间以及复现步骤。EXE 旁的 `log/` 保留最近 10 次运行日志，`notifications.log` 单独追加通知。分享相关片段前请隐藏个人路径等隐私信息。

</details>

## 项目沿革

**1.0** 由 GPT‑6.2 Sol 制作，DeepSeek-V4.1-Flash-1017 制作了初版图形界面。

**2.0 系列** 由 GPT-6.3 Astra 负责重构和后续升级。

## 上游项目与致谢

感谢以下项目的维护者和贡献者。

- [34736384/genshin-fps-unlock](https://github.com/34736384/genshin-fps-unlock) — 《原神》模块改编自 `UnlockerStub`。
- [AizawaHikaru233/PetitPlanet_fps_unlock](https://github.com/AizawaHikaru233/PetitPlanet_fps_unlock) — 《星布谷地》模块移植了 `Service/MemoryService.cs` 中的帧率定位与写入逻辑。

本项目采用 [MIT 许可证](LICENSE)。游戏名称和图标归各自权利人所有。
