#pragma once
#include "common.h"
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <fstream>
#include <sstream>
#include <optional>
#include <vector>
#include <stdexcept>
#include <climits>
namespace json = winrt::Windows::Data::Json;
struct Entry { fs::path path; int fps=0; bool betterGI=true; };

struct InvalidConfigJson : std::runtime_error {
    InvalidConfigJson() : std::runtime_error("Config.json contains invalid JSON") {}
};

struct Config {
    json::JsonObject root;
    bool needsSave=false;
    static constexpr std::array profileOrder{
        Game::Genshin,Game::Petit,Game::StarRail,Game::Honkai,
        Game::GenshinGlobal,Game::PetitGlobal,Game::StarRailGlobal,Game::HonkaiGlobal
    };
    static Config blank() {
        Config config;
        config.root.SetNamedValue(L"schemaVersion",json::JsonValue::CreateNumberValue(1));
        config.setLanguage(Language::Chinese);
        for (auto game:games) config.fillMissing(game);
        return config;
    }
    static bool isReleasedDefault(const json::JsonObject& object) {
        if (object.Size()!=profileOrder.size()+2 || object.GetNamedNumber(L"schemaVersion",-1)!=1 ||
            object.GetNamedString(L"language",L"")!=L"zh-CN") return false;
        for (auto game:profileOrder) {
            if (!object.HasKey(key(game))) return false;
            const auto value=object.Lookup(key(game));
            if (value.ValueType()!=json::JsonValueType::Object) return false;
            const auto profile=value.GetObject();
            if (profile.Size()!=2 || profile.GetNamedString(L"path",L"?")!=L"" ||
                profile.GetNamedNumber(L"fps",-1)!=defaultFps(game)) return false;
        }
        return true;
    }
    static Config load(const fs::path& path,bool allowEmpty=false) {
        std::ifstream file(path,std::ios::binary);
        if (!file) throw std::runtime_error("read config");
        file.exceptions(std::ios::badbit);
        std::string data;
        char buffer[4096];
        while (file.read(buffer,sizeof(buffer)) || file.gcount())
            data.append(buffer,static_cast<size_t>(file.gcount()));
        if (data.starts_with("\xef\xbb\xbf")) data.erase(0,3);
        if (allowEmpty && data.find_first_not_of(" \r\n\t")==std::string::npos) {
            auto empty=blank();
            empty.needsSave=true;
            return empty;
        }
        Config cfg;
        if (!json::JsonObject::TryParse(winrt::to_hstring(data),cfg.root)) {
            // The shipped 1.2.1 defaults are recognizable and lack their final brace.
            if (!json::JsonObject::TryParse(winrt::to_hstring(data+"\n}"),cfg.root) ||
                !isReleasedDefault(cfg.root)) throw InvalidConfigJson();
            cfg.needsSave=true;
        }
        if (!cfg.root.HasKey(L"schemaVersion")) {
            // Older versions used zero as the default for both Genshin profiles.
            for (auto game:{Game::Genshin,Game::GenshinGlobal}) {
                if (!cfg.root.HasKey(key(game))) continue;
                auto value=cfg.root.Lookup(key(game));
                if (value.ValueType()!=json::JsonValueType::Object) continue;
                auto item=value.GetObject();
                if (item.HasKey(L"fps") && item.Lookup(L"fps").ValueType()==json::JsonValueType::Number &&
                    item.GetNamedNumber(L"fps")==0)
                    item.SetNamedValue(L"fps",json::JsonValue::CreateNumberValue(defaultFps(game)));
            }
            cfg.root.SetNamedValue(L"schemaVersion",json::JsonValue::CreateNumberValue(1));
        }
        return cfg;
    }
    Entry get(Game g) const {
        const auto obj=root.HasKey(key(g)) ? root.GetNamedObject(key(g)) : json::JsonObject();
        auto n=obj.GetNamedNumber(L"fps",defaultFps(g));
        if (!(n>=0 && n<=INT_MAX) || n!=int(n)) throw std::runtime_error("fps");
        auto path=fs::path(obj.HasKey(L"path") ? std::wstring(obj.GetNamedString(L"path")) : L"").lexically_normal();
        return {path.make_preferred(),normalizeFps(g,int(n)),
                info(g).series!=Series::Genshin || obj.GetNamedBoolean(L"betterGI",true)};
    }
    Language language() const {
        return root.GetNamedString(L"language",L"zh-CN")==L"en" ? Language::English : Language::Chinese;
    }
    void setLanguage(Language lang) {
        root.SetNamedValue(L"language",json::JsonValue::CreateStringValue(tr(lang,L"zh-CN",L"en")));
    }
    void set(Game g,const Entry& entry) {
        fillMissing(g);
        auto obj=root.GetNamedObject(key(g));
        if (info(g).series==Series::Genshin && (!entry.betterGI || obj.HasKey(L"betterGI")))
            obj.SetNamedValue(L"betterGI",json::JsonValue::CreateBooleanValue(entry.betterGI));
        obj.SetNamedValue(L"path",json::JsonValue::CreateStringValue(entry.path.wstring()));
        obj.SetNamedValue(L"fps",json::JsonValue::CreateNumberValue(entry.fps));
    }
    bool fillMissing(Game g) {
        bool changed=false;
        if (!root.HasKey(key(g)) || root.Lookup(key(g)).ValueType()==json::JsonValueType::Null) {
            root.SetNamedValue(key(g),json::JsonObject()); changed=true;
        }
        auto item=root.GetNamedObject(key(g));
        if (!item.HasKey(L"path") || item.Lookup(L"path").ValueType()==json::JsonValueType::Null) {
            item.SetNamedValue(L"path",json::JsonValue::CreateStringValue(L"")); changed=true;
        }
        if (!item.HasKey(L"fps") || item.Lookup(L"fps").ValueType()==json::JsonValueType::Null) {
            item.SetNamedValue(L"fps",json::JsonValue::CreateNumberValue(defaultFps(g))); changed=true;
        }
        return changed;
    }
    // Auto setup repairs only the fields it owns, preserving other profiles and extensions.
    bool repairProfile(Game game) {
        if (isRegistryGame(game)) return false;
        const auto name=key(game);
        if (!root.HasKey(name) || root.Lookup(name).ValueType()!=json::JsonValueType::Object) {
            root.SetNamedValue(name,json::JsonObject());
            return fillMissing(game);
        }
        const auto item=root.GetNamedObject(name);
        bool changed=fillMissing(game);
        if (item.Lookup(L"path").ValueType()!=json::JsonValueType::String) {
            item.SetNamedValue(L"path",json::JsonValue::CreateStringValue(L""));
            changed=true;
        }
        const auto value=item.Lookup(L"fps");
        const auto fps=value.ValueType()==json::JsonValueType::Number ? value.GetNumber() : -1;
        if (!(fps>=0 && fps<=INT_MAX) || fps!=int(fps) || (fps!=0 && !validFps(game,int(fps)))) {
            item.SetNamedValue(L"fps",json::JsonValue::CreateNumberValue(defaultFps(game)));
            changed=true;
        }
        if (info(game).series==Series::Genshin && item.HasKey(L"betterGI") &&
            item.Lookup(L"betterGI").ValueType()!=json::JsonValueType::Boolean) {
            item.SetNamedValue(L"betterGI",json::JsonValue::CreateBooleanValue(true));
            changed=true;
        }
        return changed;
    }
    void save(const fs::path& path) const {
        std::wstring jsonText=L"{";
        bool first=true;
        const auto append = [&](std::wstring_view name,const std::wstring& value) {
            jsonText+=first?L"\r\n  ":L",\r\n  ";
            first=false;
            jsonText+=json::JsonValue::CreateStringValue(name).Stringify().c_str();
            jsonText+=L": ";
            jsonText+=value;
        };
        for (auto name:{L"schemaVersion",L"language"}) {
            if (root.HasKey(name)) append(name,std::wstring(root.Lookup(name).Stringify()));
        }
        for (auto game:profileOrder) {
            auto name=key(game);
            if (!root.HasKey(name)) continue;
            const auto value=root.Lookup(name);
            if (value.ValueType()!=json::JsonValueType::Object) {
                append(name,std::wstring(value.Stringify()));
                continue;
            }
            const auto profile=value.GetObject();
            std::wstring formatted=L"{";
            bool firstField=true;
            const auto appendField = [&](std::wstring_view field,const json::IJsonValue& item) {
                formatted+=firstField?L" ":L", ";
                firstField=false;
                formatted+=json::JsonValue::CreateStringValue(field).Stringify().c_str();
                formatted+=L": ";
                formatted+=item.Stringify().c_str();
            };
            for (auto field:{L"path",L"fps"})
                if (profile.HasKey(field)) appendField(field,profile.Lookup(field));
            for (const auto& field:profile)
                if (field.Key()!=L"path" && field.Key()!=L"fps") appendField(field.Key(),field.Value());
            formatted+=firstField?L"}":L" }";
            append(name,formatted);
        }
        for (const auto& field:root) {
            const auto name=field.Key();
            if (name==L"schemaVersion" || name==L"language" ||
                std::ranges::any_of(games,[&](Game game){ return name==key(game); })) continue;
            append(name,std::wstring(field.Value().Stringify()));
        }
        jsonText+=L"\r\n}\r\n";
        auto tmp=path.wstring()+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
        std::ofstream file(tmp,std::ios::binary);
        file<<winrt::to_string(jsonText);
        file.close();
        if (!file) {
            DeleteFileW(tmp.c_str());
            throw std::runtime_error("Could not write temporary Config.json");
        }
        if (!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            const auto error=GetLastError();
            DeleteFileW(tmp.c_str());
            throw std::system_error(int(error),std::system_category(),"Could not replace Config.json");
        }
    }
    template<class Edit>
    static void update(const fs::path& path,Edit&& edit,bool autoSetup=false) {
        // Serialize updates from the tray and the independent setup process.
        Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\HoYoFPSUnlocker.ConfigWrite.v1"));
        if (!lock) winrt::throw_last_error();
        const auto wait=WaitForSingleObject(lock.get(),5000);
        if (wait!=WAIT_OBJECT_0 && wait!=WAIT_ABANDONED) throw std::runtime_error("configuration is busy");
        struct Release { HANDLE mutex; ~Release(){ ReleaseMutex(mutex); } } release{lock.get()};
        const bool exists=fs::exists(path);
        Config config;
        try { config=exists ? load(path,true) : blank(); }
        catch (const InvalidConfigJson&) {
            if (!autoSetup) throw;
            auto backup=path;
            backup+=L".invalid-"+std::to_wstring(GetTickCount64())+L".bak";
            fs::copy_file(path,backup);
            config=blank();
            config.needsSave=true;
        }
        if (edit(config) || !exists || config.needsSave) config.save(path);
    }
};
