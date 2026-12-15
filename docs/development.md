# 开发指南

以下路径均相对于仓库根目录。返回[项目首页](../README.md)。

## 源码目录

| 目录 | 内容 |
| --- | --- |
| `src/app/` | 程序入口、启动请求、游戏会话和托盘菜单 |
| `src/core/` | 游戏信息、配置、安装识别、快捷方式和日志 |
| `src/fps/` | 两个游戏 DLL、注册表帧率设置和显示器刷新率 |
| `src/ui/` | 设置窗口、控件资源、布局、绘制、交互和确认页 |
| `src/resources/` | 应用图标、版本信息及嵌入的许可证资源 |

## 构建与验证

安装 Visual Studio x64 C++ 工具链、带 C++/WinRT 的 Windows SDK 和 Python 3。在仓库根目录运行 `build.cmd` 生成 `dist/HoYoFPSUnlocker-<版本>-win-x64.zip`，构建文件位于 `build/`。

`packaging/package_zip.py` 将 `packaging/runtime/` 中的默认配置和自动配置脚本复制到运行包，与 EXE 放在同一目录。程序读写的是 EXE 旁的 `Config.json`。

构建时使用系统 UCRT，静态链接 C++ 标准库和编译器运行库。主程序和离线测试共用构建时生成的 `settings.lib`，无需随运行包分发。

离线测试源码位于 `tests/offline_test.cpp`。运行 `build.cmd test` 可验证安装识别、配置迁移、快捷方式、双语界面、注册表帧率设置和日志轮换。测试使用临时安装样本。

### 构建目录

| 目录 | 用途 |
| --- | --- |
| `build/obj/` | 编译和链接中间文件 |
| `build/package/` | 当前运行包的 EXE、DLL、默认配置和 BAT |
| `build/tests/` | 离线测试程序及其工作目录 |
| `build/temp/YYYY-MM-DD/` | 临时验证脚本、截图和隔离样本 |

前三个目录复用固定文件名，不按版本累积。`build.cmd temp` 创建并输出当天的临时目录。需要长期保留的文件请移出临时目录。

普通构建和测试构建开始时自动检查过期目录。也可以单独运行 `build.cmd clean`，无需编译。只清理 `build/temp/` 下带 `.hoyofps-temp` 标记、按日期命名且整棵目录树至少 7 天未修改的目录。含符号链接、目录联接或其他重解析点的目录会跳过。清理不涉及运行包、测试程序或 `dist/`。
