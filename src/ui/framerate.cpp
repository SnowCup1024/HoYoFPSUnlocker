#include "settings.h"
#include "../app/session.h"

void SettingsWindow::updateFpsControls(size_t row, bool syncText) {
    const auto game = gameAt(row);
    const auto& profile = profiles[size_t(game)];
    const auto field = control(row, IDC_GAME_FPS);
    const auto value = std::to_wstring(profile.fps);
    if (syncText && text(field) != value) {
        const bool previous = rendering;
        rendering = true;
        set(field, value);
        rendering = previous;
    }
    EnableWindow(control(row, IDC_GAME_FPS_MINUS),profile.fps>minimumFps);
    EnableWindow(control(row, IDC_GAME_FPS_PLUS),profile.fps<maximumFps);
}

void SettingsWindow::showRegistryControls(size_t row,const RegistryFps& current) {
    const auto game=gameAt(row);
    const bool available=current.result==GraphicsResult::Applied;
    const auto inGame=current.values[0];
    auto value=available ? std::to_wstring(inGame) : L"—";
    if (available && info(game).series==Series::Honkai && inGame!=current.values[1])
        value+=L"/"+std::to_wstring(current.values[1]);
    set(control(row, IDC_GAME_PATH),L"HKCU\\"+current.branch);
    const auto field=control(row, IDC_GAME_FPS_VALUE);
    // Keep paired limits such as 480/360 legible in the compact field.
    auto font=value.size()>5 ? fonts.bodyStrong : fonts.heading;
    SendMessageW(field,WM_SETFONT,reinterpret_cast<WPARAM>(font),FALSE);
    set(field,value);
    EnableWindow(control(row, IDC_GAME_FPS_MINUS),available && nextRegistryFps(game,inGame,-1).has_value());
    EnableWindow(control(row, IDC_GAME_FPS_PLUS),available && nextRegistryFps(game,inGame,1).has_value());
}

RegistryFps SettingsWindow::currentRegistry(Game game) const {
    if (!preview) return readRegistryFps(game,installations);
    const int fps = profiles[size_t(game)].fps;
    return {graphicsRegistryPaths(game).primary,GraphicsResult::Applied,{fps,fps},{}};
}

void SettingsWindow::readRegistryControls(size_t row) {
    const auto game=gameAt(row);
    try {
        showRegistryControls(row,currentRegistry(game));
    } catch (const std::system_error& error) {
        log.write("无法读取游戏注册表帧率",error.code().value());
        showRegistryControls(row,{graphicsRegistryPaths(game).primary,GraphicsResult::InvalidSettings,{},{}});
    }
}

void SettingsWindow::stepRegistryFps(size_t row,int direction) {
    const auto game=gameAt(row);
    const auto current=currentRegistry(game);
    showRegistryControls(row,current);
    if (current.result!=GraphicsResult::Applied) {
        feedback(label(L"无法读取当前帧率，请在游戏内保存一次画质设置。",L"Current FPS is unavailable. Save the graphics settings in the game."),
            FeedbackKind::Error);
        return;
    }
    const auto target=nextRegistryFps(game,current.values[0],direction);
    if (!target) return;
    const auto [valueName,fields]=registryGraphics(game);
    auto message=regionTitle(game,lang)+L"\n\n"
        +label(L"注册表键：\n",L"Registry key:\n")+L"HKEY_CURRENT_USER\\"+current.branch+L"\n\n"
        +label(L"值名称：\n",L"Value name:\n")+valueName
        +label(L"\n值类型：REG_BINARY（UTF-8 JSON）\n\n将写入的 JSON 字段（当前 → 目标）",
               L"\nValue type: REG_BINARY (UTF-8 JSON)\n\nJSON fields (current → target)");
    for (size_t i=0;i<fields.size();++i) {
        const auto field=L"\""+std::wstring(fields[i])+L"\":";
        message+=L"\n"+field+std::to_wstring(current.values[i])+L" → "+field+std::to_wstring(*target);
        if (fields.size()>1) message+=i==0 ? label(L"（局内）",L" (in combat)") : label(L"（局外）",L" (outside combat)");
    }
    beginReview(label(L"确认修改注册表",L"Confirm registry change"),message,RegistryChange{row,current,*target});
}

void SettingsWindow::commitRegistry(const RegistryChange& change) {
    const auto& [row,current,target]=change;
    const auto game=gameAt(row);
    if (preview) {
        profiles[size_t(game)].fps=target;
        feedback(label(L"已模拟更新帧率。",L"Simulated FPS change."),FeedbackKind::Success);
        return;
    }
    if (findRunning(game,profiles[size_t(game)].path)) {
        feedback(label(L"请退出游戏后再修改帧率。",L"Close the game before changing its frame rate."),FeedbackKind::Warning);
        return;
    }
    GraphicsResult result;
    try {
        result=setRegistryFps(game,target,installations,&current);
    } catch (const std::system_error& error) {
        log.write("无法写入游戏注册表帧率",error.code().value());
        feedback(label(L"无法写入注册表，请检查权限。",L"Could not write to the registry. Check access permissions."),FeedbackKind::Error);
        return;
    }
    readRegistryControls(row);
    if (result==GraphicsResult::Applied) {
        const auto name=winrt::to_string(key(game))+" 已写入注册表帧率";
        log.write(name.c_str(),static_cast<unsigned long>(target));
        feedback(label(L"已写入注册表。",L"Registry setting updated."),FeedbackKind::Success);
    } else if (result==GraphicsResult::ChangedSettings) {
        feedback(label(L"注册表设置已变化，请重新确认。",L"The registry settings changed. Confirm the new value again."),FeedbackKind::Warning);
    } else {
        feedback(label(L"无法写入帧率，请检查游戏画质设置。",L"Could not write FPS. Check the game's graphics settings."),FeedbackKind::Error);
    }
}

void SettingsWindow::setFps(size_t row, int fps) {
    const auto game = gameAt(row);
    auto next = profiles[size_t(game)];
    if (next.fps == fps || next.follow) return;
    next.fps = fps;
    updateProfile(game, std::move(next));
}

void SettingsWindow::stepFps(size_t row, int delta) {
    const auto game = gameAt(row);
    if (isRegistryGame(game)) {
        stepRegistryFps(row,delta);
        return;
    }
    static constexpr std::array levels{minimumFps,120,240,360,maximumFps};
    const int current = profiles[size_t(game)].fps;
    if (delta > 0) {
        const auto next = std::ranges::upper_bound(levels, current);
        if (next != levels.end()) setFps(row, *next);
    } else {
        const auto next = std::ranges::lower_bound(levels, current);
        if (next != levels.begin()) setFps(row, *std::prev(next));
    }
    updateFpsControls(row);
}

void SettingsWindow::editFps(size_t row, bool finish) {
    if (rendering || isRegistryGame(gameAt(row))) return;
    const auto input = text(control(row, IDC_GAME_FPS));
    wchar_t* end{};
    const auto value = std::wcstol(input.c_str(), &end, 10);
    if (end != input.c_str() && !*end)
        setFps(row, int(std::clamp<long>(value,minimumFps,maximumFps)));
    updateFpsControls(row, finish);
}

void SettingsWindow::toggleFollow(size_t row) {
    const auto game = gameAt(row);
    if (isRegistryGame(game)) return;
    auto next = profiles[size_t(game)];
    next.follow = !next.follow;
    if (updateProfile(game,std::move(next))) render();
}
