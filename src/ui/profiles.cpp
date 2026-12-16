#include "settings.h"

void SettingsWindow::readProfiles() {
    if (preview) return;
    try {
        const auto config = fs::exists(file) ? Config::load(file, true) : Config::blank();
        lang = config.language();
        for (auto game : games) {
            if (isRegistryGame(game)) continue;
            auto& profile = profiles[size_t(game)];
            try {
                const auto entry = config.get(game);
                profile.path = entry.path.wstring();
                profile.betterGI = entry.betterGI;
                profile.follow = entry.fps == 0;
                if (entry.fps) profile.fps = entry.fps;
            } catch (...) {
                // Never reuse a stale path when a profile becomes invalid.
                profile = GameSettings{};
            }
        }
    } catch (...) {
        feedback(label(L"无法读取 Config.json，请检查文件格式。",
                       L"Could not read Config.json. Check the file format."), FeedbackKind::Error);
    }
}

Entry SettingsWindow::configEntry(const GameSettings& profile) {
    return {fs::path(profile.path), profile.follow ? 0 : profile.fps, profile.betterGI};
}

template<class Edit>
bool SettingsWindow::persist(Edit&& edit) {
    if (preview) return true;
    try {
        Config::update(file, edit);
        if (owner) PostMessageW(owner, configChangedMessage, 0, 0);
        return true;
    } catch (const winrt::hresult_error& error) {
        log.write("配置更新失败", error.code().value);
    } catch (const std::exception& error) {
        log.write(error.what());
    }
    feedback(label(L"无法更新 Config.json，请检查文件格式和写入权限。",
                   L"Could not update Config.json. Check its format and write permissions."),
        FeedbackKind::Error);
    return false;
}

bool SettingsWindow::updateProfile(Game game,GameSettings next) {
    if (!persist([&](Config& config){
            config.set(game,configEntry(next));
            return true;
        })) return false;
    profiles[size_t(game)] = std::move(next);
    return true;
}

void SettingsWindow::scan() {
    if (preview) return;
    std::array<std::optional<fs::path>, games.size()> detected;
    bool changed = false;
    for (auto game : games) {
        auto& profile = profiles[size_t(game)];
        if (isRegistryGame(game)) {
            const auto path=discover(game,installations);
            profile.path=path.wstring();
            profile.installed=supportedInstallation(game,path,installations);
            continue;
        }
        profile.installed = supportedInstallation(game, profile.path, installations);
        if (profile.installed) continue;
        auto found = discover(game, installations);
        if (!supportedInstallation(game,found,installations)) continue;
        detected[size_t(game)] = std::move(found);
        changed = true;
    }
    if (!changed || !persist([&](Config& config){
            for (auto game : games) {
                const auto& path = detected[size_t(game)];
                if (!path) continue;
                auto entry = config.get(game);
                if (supportedInstallation(game,entry.path,installations)) continue;
                entry.path = *path;
                config.set(game,entry);
            }
            return true;
        })) return;
    readProfiles();
    for (auto game : games) {
        if (isRegistryGame(game)) continue;
        auto& profile = profiles[size_t(game)];
        profile.installed = supportedInstallation(game,profile.path,installations);
    }
}

void SettingsWindow::setRegion(unsigned next) {
    if (next == region) return;
    region = next;
    scrollOffset = 0;
    render();
}

void SettingsWindow::setLanguage(Language next) {
    if (next == lang || !persist([&](Config& config){
            config.setLanguage(next);
            return true;
        })) return;
    // A transient status belongs to the previous UI language.
    feedbackMessage.clear();
    lang = next;
    fonts.create(dpi, lang == Language::Chinese);
    applyFonts();
    render();
}
