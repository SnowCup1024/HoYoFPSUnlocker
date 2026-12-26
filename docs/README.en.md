<h1 align="center">HoYoFPSUnlocker</h1>

<p align="center">Set individual frame rate limits for <em>Genshin Impact</em>, <em>Petit Planet</em>, <em>Honkai: Star Rail</em>, and <em>Honkai Impact 3rd</em> on Windows.</p>

<p align="center">
  <a href="https://github.com/SnowCup1024/HoYoFPSUnlocker/releases/latest"><strong>Download the latest release</strong></a> ·
  <a href="https://github.com/SnowCup1024/HoYoFPSUnlocker/releases">Release notes</a> ·
  <a href="https://github.com/SnowCup1024/HoYoFPSUnlocker/issues">Report an issue</a> ·
  <a href="development.en.md">Developer guide</a> ·
  <a href="https://github.com/SnowCup1024/HoYoFPSUnlocker">简体中文</a>
</p>

<p align="center">
  <img src="settings-en.svg" width="720" alt="Global settings showing Genshin Impact at 120 FPS, Petit Planet following the display refresh rate, and both Honkai games side by side">
</p>

## Supported games and frame rates

| Game | Default | Available settings |
| --- | --- | --- |
| *Genshin Impact* · 《原神》 | 120 FPS | 60–480 FPS or follow the display refresh rate |
| *Petit Planet* · 《星布谷地》 | Follow the display refresh rate | 60–480 FPS or follow the display refresh rate |
| *Honkai: Star Rail* · 《崩坏：星穹铁道》 | Current game setting | 30, 60, 120 FPS |
| *Honkai Impact 3rd* · 《崩坏3》 | Current game setting | 30, 60, 120, 240, 360, 480 FPS |

## Before you start

HoYoFPSUnlocker is a third-party tool. Review each game's terms of service before using it.

- For *Genshin Impact*, the tool sets the frame rate limit in memory once at launch. For *Petit Planet*, it checks the limit every second and restores the launch target if the game resets it. Keep the tool running while playing *Petit Planet*.
- For *Honkai: Star Rail* and *Honkai Impact 3rd*, the tool writes the new settings to the Windows registry after you confirm the changes.

## Quick start

1. Download the archive ending in `-win-x64.zip` from [Releases](https://github.com/SnowCup1024/HoYoFPSUnlocker/releases/latest). Extract all files to the folder where you plan to keep the tool.
2. Double-click `HoYoFPSUnlocker.exe`. The tool starts in the system tray. Right-click its icon and select **Settings**.
3. Select your region. **CN** and **Global** have separate settings, so configure each region you use.

### *Genshin Impact* and *Petit Planet*

Select **Auto setup** and confirm. The tool fills in the paths for installed games it detects and creates desktop shortcuts, keeping your existing frame rate settings. To create a shortcut for just one game, select **More** next to its name.

Use − or + to step through 60, 120, 240, 360 and 480 FPS, or enter any whole number from 60 to 480. Enable **Follow refresh rate** to use the refresh rate of the monitor where the game starts. Moving the window or editing settings during play leaves the current limit unchanged. A Windows notification confirms that changes apply on the next launch.

For *Genshin Impact*, **BetterGI compatibility mode** is on by default under **More**. Run HoYoFPSUnlocker first, then launch the game through BetterGI’s capture feature. If the tool detects the capture overlay at startup, it displays **60 FPS · BetterGI** next to the game title and keeps the 60 FPS limit until the game exits. If it detects the overlay after a higher limit takes effect, it sends one Windows notification and keeps that limit.

Select **Launch** or double-click the desktop shortcut. Shortcut names include `【FPS解锁】` by default. You can rename them without affecting how they work. Closing the settings window leaves it in the system tray.

### *Honkai: Star Rail* and *Honkai Impact 3rd*

Click − or + next to the frame rate, review the registry path and the current and proposed values, then select **Confirm**. The change takes effect the next time you start the game.

When *Honkai Impact 3rd* uses different frame rate limits inside and outside stages, the tool displays both. For example, `60/30` means 60 FPS during stages and 30 FPS elsewhere. Confirming a change sets both limits to the target shown on the confirmation screen.

Both games read their settings directly from the registry. You can exit the tool and start either game normally.

## Frequently asked questions

<details>
<summary>Why isn't my game listed?</summary>

Check that the official launcher recognizes the installation. Select **CN** for 米哈游启动器 or **Global** for HoYoPlay. If the game still doesn't appear, select **Rescan**.

For *Genshin Impact* and *Petit Planet*, you can also select **Locate…** and choose the game's executable file.

</details>

<details>
<summary>What if the tool can't read the frame rate for <em>Honkai: Star Rail</em> or <em>Honkai Impact 3rd</em>?</summary>

Save your graphics settings in the game, exit the game, then select **Rescan** in the tool. Click the registry path to open the corresponding key in Registry Editor.

</details>

<details>
<summary>How do I keep my settings and shortcuts when updating?</summary>

When upgrading to 2.0.3 Beta 2 or later, exit the old version from the system tray and replace only `HoYoFPSUnlocker.exe`. Keep your existing `Config.json` and shortcuts. You can remove the two game DLLs from earlier versions.

</details>

<details>
<summary>How do I launch a game or preview the interface from the command line?</summary>

Open PowerShell in the tool's folder. For example, run `.\HoYoFPSUnlocker.exe -genshinImpact` to launch the CN version of *Genshin Impact*.

| Game | CN | Global |
| --- | --- | --- |
| *Genshin Impact* | `-genshinImpact` | `-genshinImpactGlobal` |
| *Petit Planet* | `-petitplanet` | `-petitplanetGlobal` |

Run `.\HoYoFPSUnlocker.exe -test.debug` to preview settings for all games in a separate window. The preview uses simulated data and discards changes when you close it.

</details>

<details>
<summary>How do I share logs when reporting a problem?</summary>

Open an [issue](https://github.com/SnowCup1024/HoYoFPSUnlocker/issues) with the tool version, game, region, time of the problem, and steps to reproduce it. The `log/` folder next to the executable contains logs for the last 10 runs. Notifications are appended to `notifications.log`. Remove personal paths and other private information before sharing excerpts.

</details>

## Project history

**1.0** was built by GPT‑6.2 Sol. DeepSeek-V4.1-Flash-1017 created the original graphical interface.

**2.0 series** — GPT-6.3 Astra refactored the project and developed subsequent updates.

## Upstream projects and acknowledgments

Thanks to the maintainers and contributors of both projects.

- [34736384/genshin-fps-unlock](https://github.com/34736384/genshin-fps-unlock) — The *Genshin Impact* module adapts code from `UnlockerStub`.
- [AizawaHikaru233/PetitPlanet_fps_unlock](https://github.com/AizawaHikaru233/PetitPlanet_fps_unlock) — The *Petit Planet* module ports the logic for locating and updating the frame rate limit from `Service/MemoryService.cs`.

HoYoFPSUnlocker is available under the [MIT License](../LICENSE). Game names and icons belong to their respective owners.
