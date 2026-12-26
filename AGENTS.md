# HoYoFPSUnlocker 项目指令

本仓库维护 Windows x64 帧率工具。以用户本次要求为准，保留已有改动。任务范围内可自行编辑、构建、用隔离样本验证并修复问题。扩大范围、改变公开兼容约定或执行不可逆操作前，若尚未获得授权，先确认。

## 按任务查阅

- **设置与托盘**：窗口和控件见 `src/ui/settings.h`、`src/ui/settings.rc`、`src/ui/settings_ids.h`，布局和绘制见 `src/ui/layout.cpp`、`src/ui/painting.cpp` 和 `src/ui/theme.h`，托盘与启动请求见 `src/app/tray.h` 和 `src/app/app.cpp`。正常模式只显示已验证安装的游戏。保留双区服和中英文切换，首次打开和切换后控件应完整显示。游戏列表按区服固定名称，国服用中文，国际服用英文。自动配置说明按界面语言决定双语名称的先后。
- **安装、配置与快捷方式**：见 `src/core/config.h`、`src/core/installations.h`、`src/core/shortcuts.h`、`src/core/common.h` 和默认配置 `packaging/runtime/Config.json`。兼容旧配置和已有快捷方式。原神和星布谷地支持高级启动，当前配置中 `fps: 0` 表示跟随屏幕刷新率。界面和 BAT 的自动配置都只处理这两款游戏。快捷方式复用游戏图标，名称加 `【FPS解锁】`，重名时追加序号。
- **帧率**：只改请求涉及的游戏。原神见 `src/fps/genshin.cpp`，星布谷地见 `src/fps/petit.cpp`。仅这两个模块有上游，来源见 `README.md` 的「上游项目与致谢」。星穹铁道和崩坏3见 `src/fps/registry_fps.h`，从设置页直接启动官方安装目录的 EXE。每次通过加减按钮写入固定注册表项前，都要在设置窗口内展示变更并取得用户确认。
- **崩溃与通知**：见 `src/core/log.h`。运行日志保留最近 10 次，`notifications.log` 持续追加。

## 验证边界

- 纯文档改动只检查文字、链接和路径，不升版本、不构建。
- 编译和打包按 `docs/development.md` 的「构建与验证」使用 `build.cmd`。复用 `packaging/package_zip.py` 对 `dist/` 下运行 ZIP 的校验。根目录的 `LICENSE` 统一保留本项目及两个上游的版权声明和 MIT 全文，由 `src/resources/licenses.rc` 嵌入 EXE 和《原神》组件。《星布谷地》模块直接链接到 EXE，《原神》DLL 作为资源内置，运行包不单独分发 DLL。
- 用户要求或存在明确回归风险时，做针对性的离线验证。离线测试源码在 `tests/offline_test.cpp`。界面可用 `HoYoFPSUnlocker.exe -test.debug` 预览全部游戏，修改仅在内存中生效。只有需要整组离线检查时才用 `build.cmd test`。禁止恢复或运行已移除的冒烟测试。
- 调试和验证只用临时配置与隔离样本。临时脚本、截图和预览副本放在 `build.cmd temp` 输出的日期目录内，不散放在 `build/` 根目录。清理规则见 `docs/development.md` 的「构建目录」。禁止启动真实游戏、写入真实游戏注册表或改动用户桌面快捷方式。游戏内实测留给用户。

## 交付

修复本次改动引起的问题，只重验失败或受后续修改影响的部分。软件更新未指定版本时沿用现有版本顺序。用户已授权每次更新后提交推送时，完成必要检查后只提交本次改动并推送，无需逐次确认。打标签和发布 GitHub Release 需用户明确授权。

交付时简述改动、实际验证结果和仍需用户确认的事项。若有阻塞，说明具体原因和未完成的部分。
