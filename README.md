<h1 align="center">HoYoFPSUnlocker</h1>

<p align="center">在 Windows 上为原神、星布谷地、崩坏：星穹铁道和崩坏3分别设置帧率。<br>支持国服与国际服 · 简体中文与 English · Windows x64</p>

<p align="center">
  <a href="https://github.com/SnowCup1024/HoYoFPSUnlocker/releases/latest"><strong>下载最新正式版</strong></a> ·
  <a href="https://github.com/SnowCup1024/HoYoFPSUnlocker/releases">更新记录</a> ·
  <a href="https://github.com/SnowCup1024/HoYoFPSUnlocker/issues">反馈问题</a> ·
  <a href="docs/development.md">开发指南</a>
</p>

<p align="center">
  <img src="docs/settings.png" width="720" alt="国服设置页，原神使用 120 FPS，星布谷地跟随屏幕刷新率，星穹铁道和崩坏3并排显示">
  <br><sub>界面示例使用米哈游启动器图标和模拟数据。实际使用时只显示已识别的游戏。</sub>
</p>

## 支持哪些帧率？

| 游戏 | 初始设置 | 可选帧率 |
| --- | --- | --- |
| 原神 · Genshin Impact | 120 FPS | 60–480 FPS 或跟随屏幕刷新率 |
| 星布谷地 · Petit Planet | 跟随屏幕刷新率 | 60–480 FPS 或跟随屏幕刷新率 |
| 崩坏：星穹铁道 · Honkai: Star Rail | 读取游戏当前设置 | 30、60、120 FPS |
| 崩坏3 · Honkai Impact 3rd | 读取游戏当前设置 | 30、60、120、240、360、480 FPS |

> 这是第三方工具。原神和星布谷地会在游戏运行时调整内存中的帧率上限。星穹铁道和崩坏3会在你确认后修改游戏的注册表设置。使用前请了解相应游戏的服务条款。

## 快速开始

1. 在 [Releases](https://github.com/SnowCup1024/HoYoFPSUnlocker/releases/latest) 下载文件名以 `-win-x64.zip` 结尾的运行包，完整解压到准备长期存放的文件夹。
2. 双击 `HoYoFPSUnlocker.exe`。如果没有看到窗口，右键单击任务栏通知区域的工具图标，选择「设置」。
3. 选择「国服」或「国际服」。两个区服可以分别设置，切换界面语言不会改变游戏名称。

### 原神和星布谷地

点击「自动配置」并确认，工具会为两个区服中已检测到的这两款游戏填写路径并创建桌面快捷方式。**已有帧率设置会保留。** 如果只想给一款游戏创建快捷方式，点击它旁边的「更多」。

在设置页输入目标 FPS，或开启「跟随刷新率」。使用多台显示器时，工具会跟随游戏窗口所在的屏幕，范围为 60–480 FPS。

点击「启动游戏」，以后也可以直接双击带有 **【FPS解锁】** 的桌面快捷方式。游戏期间请保持工具运行，关闭设置窗口后它会留在托盘。

### 崩坏：星穹铁道和崩坏3

**先退出游戏**，再点击帧率旁的 − 或 +。核对确认页上的注册表路径和修改前后的数值，确认后再启动游戏。这两款游戏无需工具常驻。

崩坏3的局内、局外帧率不同时，界面会分别显示两个数值。例如 `60/30` 表示局内 60、局外 30。加减以局内帧率为准，确认后两个值会同步更新。

## 常见问题

<details>
<summary>为什么列表里没有我的游戏？</summary>

先确认官方启动器能识别游戏，再切换到对应区服，点击「重新检测」。原神和星布谷地还可以点击「选择游戏」手动指定 EXE。

部分游戏的国服和国际服使用相同的文件名。工具会通过启动器登记或安装目录中的游戏标识核对区服。崩坏3国际服支持 HoYoPlay 的 `bh3_global` 客户端。

</details>

<details>
<summary>读不到星穹铁道或崩坏3的帧率怎么办？</summary>

先在游戏内保存一次画质设置，退出游戏，再回到工具点击「重新检测」。点击注册表路径可以打开注册表编辑器并定位到对应项。此操作会更新编辑器记住的上次访问位置，Windows 可能提示确认权限。

</details>

<details>
<summary>升级时怎么保留设置和快捷方式？</summary>

从托盘退出旧版，备份原目录中的 `Config.json`。将新版完整解压到原目录，保留自己的配置文件。工具路径不变时可以继续使用原来的快捷方式。再次自动配置会为同名快捷方式追加序号。

</details>

<details>
<summary>如何从命令行启动或预览界面？</summary>

在工具目录打开 PowerShell，例如用 `.\HoYoFPSUnlocker.exe -genshinImpact` 启动国服原神。

| 游戏 | 国服 | 国际服 |
| --- | --- | --- |
| 原神 | `-genshinImpact` | `-genshinImpactGlobal` |
| 星布谷地 | `-petitplanet` | `-petitplanetGlobal` |

双击运行包中的 `自动配置并生成快捷方式.bat` 也能为这两款游戏执行自动配置。

使用 `.\HoYoFPSUnlocker.exe -test.debug` 可在独立窗口预览所有游戏。预览使用模拟数据，游戏图标以首字代替。关闭后丢弃改动，不会启动游戏、写入游戏注册表或创建桌面快捷方式。

</details>

<details>
<summary>遇到问题时，怎么提供日志？</summary>

请在 [Issues](https://github.com/SnowCup1024/HoYoFPSUnlocker/issues) 中注明工具版本、游戏和区服、问题发生时间以及复现步骤。EXE 旁的 `log/` 保留最近 10 次运行日志，`notifications.log` 单独追加通知。分享相关片段前请隐藏个人路径等隐私信息。

</details>

## 项目沿革

**1.0** 由 GPT‑6.2 Sol 制作，DeepSeek-V4.1-Flash-1017 制作了初版图形界面（GUI）。

**2.0 系列** 由 GPT-6.3 Astra 重构。设置窗口改为白底列表，加入窗口内确认和独立预览。源码按应用、配置、帧率、界面和资源分区，原先集中在一个文件中的窗口代码拆分为布局、绘制、交互等独立模块。主程序与离线测试共用界面实现，EXE 和两个 DLL 改用系统通用 C 运行库，减少了重复打包的代码。

## 上游项目与致谢

感谢以下项目的维护者和贡献者。

- [34736384/genshin-fps-unlock](https://github.com/34736384/genshin-fps-unlock) — 原神模块改编自 `UnlockerStub`。
- [AizawaHikaru233/PetitPlanet_fps_unlock](https://github.com/AizawaHikaru233/PetitPlanet_fps_unlock) — 星布谷地模块移植了 `Service/MemoryService.cs` 中的帧率定位与写入逻辑。

本项目采用 [MIT 许可证](LICENSE)。游戏名称和图标归各自权利人所有。
