# 开发指南

[项目首页](../README.md) · [English](development.en.md)

以下路径均相对于仓库根目录。

## 源码目录

| 目录 | 内容 |
| --- | --- |
| `src/app/` | 程序入口、启动请求、游戏会话和托盘菜单和 Windows 通知 |
| `src/core/` | 游戏信息、配置、安装识别、快捷方式和日志 |
| `src/fps/` | 游戏帧率模块、注册表帧率设置和显示器刷新率 |
| `src/ui/` | 设置窗口、控件资源、布局、绘制、交互和确认页 |
| `src/resources/` | 应用图标、版本信息及嵌入的许可证资源 |

## 通知与配置

Windows 通知的中英文文案集中在 [notifications.h](../src/app/notifications.h)，每条文案先写简体中文，再写英文。[app.cpp](../src/app/app.cpp) 负责触发通知，BetterGI 的托盘提示与系统通知共用正文。

自动配置只处理《原神》和《星布谷地》的两个区服。缺失或无效的字段按默认值补齐，有效设置会保留。如果整份 JSON 无法解析，自动配置会先在原目录备份为 `Config.json.invalid-<编号>.bak`，再重建配置。

## 构建与验证

安装 Visual Studio x64 C++ 工具链、带 C++/WinRT 的 Windows SDK 和 Python 3。在仓库根目录运行 `build.cmd` 生成 `dist/HoYoFPSUnlocker-<版本>-win-x64.zip`，构建文件位于 `build/`。

`packaging/package_zip.py` 将 `packaging/runtime/` 中的默认配置和自动配置脚本复制到运行包，与 EXE 放在同一目录。程序读写的是 EXE 旁的 `Config.json`。

《星布谷地》模块直接链接到 EXE，首次调整前会检查游戏窗口能否绘制。《原神》DLL 在 `build/obj/` 中生成并嵌入 EXE。启动时，工具在临时目录中新建文件，逐字节比对内置资源，加载期间阻止写入和删除，会话结束后尝试清理。

主程序用同一个 1000 毫秒计时器检测进程并通知各游戏会话。两个模块首次调整后等待各自的自动重置事件，每次唤醒只在帧率上限与启动目标不同时写回。退出时会唤醒等待中的线程。

构建时使用系统 UCRT，静态链接 C++ 标准库和编译器运行库。主程序和离线测试共用构建时生成的 `settings.lib`，无需随运行包分发。

### 离线测试

运行 `build.cmd test` 只编译测试所需的界面、资源和[测试程序](../tests/offline_test.cpp)，输出到 `build/tests/`。该命令不会生成主程序、游戏 DLL 或发行 ZIP。源码未变时，可以直接运行 `build\tests\offline.exe` 复测。

测试按功能分组，使用临时安装样本、私有注册表和临时快捷方式目录。界面检查覆盖键盘导航、区服与语言切换、帧率输入和取消确认等操作。需要检查悬停颜色、焦点样式或不同缩放比例下的布局时，使用已有的 `HoYoFPSUnlocker.exe -test.debug` 手动预览。

### 构建目录

| 目录 | 用途 |
| --- | --- |
| `build/obj/` | 编译和链接中间文件 |
| `build/package/` | 当前运行包的 EXE、默认配置和 BAT |
| `build/tests/` | 离线测试程序、测试编译产物及临时样本 |
| `build/temp/YYYY-MM-DD/` | 临时验证脚本、截图和隔离样本 |

前三个目录复用固定文件名，不按版本累积。`build.cmd temp` 创建并输出当天的临时目录。需要长期保留的文件请移出临时目录。

普通构建和测试构建开始时自动检查过期目录。也可以单独运行 `build.cmd clean`，无需编译。只清理 `build/temp/` 下带 `.hoyofps-temp` 标记、按日期命名且整棵目录树至少 7 天未修改的目录。含符号链接、目录联接或其他重解析点的目录会跳过。清理不涉及运行包、测试程序或 `dist/`。
