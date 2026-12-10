#pragma once
#include "config.h"
#include <optional>
#include <span>

inline constexpr wchar_t honkaiGraphicsValue[]=L"GENERAL_DATA_V2_PersonalGraphicsSettingV2_h3480068519";
inline constexpr wchar_t starRailGraphicsValue[]=L"GraphicsSettings_Model_h2986158309";
inline constexpr std::array honkaiFpsFields{L"TargetFrameRateForInLevel",L"TargetFrameRateForOthers"};
inline constexpr std::array starRailFpsFields{L"FPS"};
inline constexpr std::array honkaiFps{60,120,240,360,480};

inline std::span<const int> registryFpsLevels(Game game) {
    if (info(game).series==Series::StarRail) return starRailFps;
    return honkaiFps;
}

inline std::string_view graphicsJson(std::string_view original) {
    if (original.starts_with("\xef\xbb\xbf")) original.remove_prefix(3);
    const auto end=original.find_last_not_of('\0');
    return end==std::string_view::npos ? std::string_view{} : original.substr(0,end+1);
}

// Validate the entire document, then replace only the top-level FPS tokens.
// Unity stores this as UTF-8 REG_BINARY, sometimes with a terminal NUL.
template<size_t count>
inline std::optional<std::string> graphicsWithFps(const std::string& original,int fps,
        const std::array<const wchar_t*,count>& fields) {
    const auto document=graphicsJson(original);
    if (document.empty()) return std::nullopt;
    const auto first=size_t(document.data()-original.data());
    const auto end=first+document.size();
    json::JsonObject parsed;
    if (!json::JsonObject::TryParse(winrt::to_hstring(document),parsed)) return std::nullopt;

    for (auto field:fields) {
        if (!parsed.HasKey(field) || parsed.Lookup(field).ValueType()!=json::JsonValueType::Number)
            return std::nullopt;
    }

    struct Span { size_t first{},length{}; };
    std::array<Span,count> replacements{};
    std::vector<size_t> order;
    auto skipSpace=[&](size_t i) { return original.find_first_not_of(" \t\r\n",i); };
    auto stringEnd=[&](size_t i) {
        for (++i; i<end; ++i) {
            if (original[i]=='\\') ++i;
            else if (original[i]=='"') return i+1;
        }
        return end;
    };
    for (auto i=skipSpace(skipSpace(first)+1); i<end && original[i]!='}';) {
        const auto nameEnd=stringEnd(i);
        const auto name=json::JsonValue::Parse(winrt::to_hstring(
            std::string_view(original).substr(i,nameEnd-i))).GetString();
        const auto value=skipSpace(skipSpace(nameEnd)+1);
        size_t next=value;
        int depth=0;
        while (next<end) {
            const auto c=original[next];
            if (c=='"') { next=stringEnd(next); continue; }
            if (depth==0 && (c==',' || c=='}')) break;
            if (c=='{' || c=='[') ++depth;
            if (c=='}' || c==']') --depth;
            ++next;
        }
        for (size_t field=0; field<fields.size(); ++field) {
            if (name!=fields[field]) continue;
            if (replacements[field].length) return std::nullopt;
            auto last=original.find_last_not_of(" \t\r\n",next-1);
            replacements[field]={value,last-value+1};
            order.push_back(field);
        }
        i=next<end && original[next]==',' ? skipSpace(next+1) : end;
    }
    if (order.size()!=replacements.size()) return std::nullopt;
    auto updated=original;
    const auto target=std::to_string(fps);
    for (auto it=order.rbegin(); it!=order.rend(); ++it) {
        const auto span=replacements[*it];
        updated.replace(span.first,span.length,target);
    }
    return updated;
}

enum class GraphicsResult { Applied, MissingSettings, InvalidSettings, ChangedSettings };

inline GraphicsResult readGraphicsValue(HKEY settings,const wchar_t* value,std::string& data) {
    DWORD bytes{};
    auto status=RegGetValueW(settings,nullptr,value,RRF_RT_REG_BINARY,nullptr,nullptr,&bytes);
    if (status==ERROR_FILE_NOT_FOUND || status==ERROR_PATH_NOT_FOUND) return GraphicsResult::MissingSettings;
    if (status==ERROR_UNSUPPORTED_TYPE) return GraphicsResult::InvalidSettings;
    if (status!=ERROR_SUCCESS) throw std::system_error(int(status),std::system_category());
    if (!bytes || bytes>1024*1024) return GraphicsResult::InvalidSettings;
    data.resize(bytes);
    status=RegGetValueW(settings,nullptr,value,RRF_RT_REG_BINARY,nullptr,data.data(),&bytes);
    if (status==ERROR_MORE_DATA || status==ERROR_FILE_NOT_FOUND || status==ERROR_UNSUPPORTED_TYPE)
        return GraphicsResult::ChangedSettings;
    if (status!=ERROR_SUCCESS) throw std::system_error(int(status),std::system_category());
    data.resize(bytes);
    return GraphicsResult::Applied;
}

struct RegistryFps {
    std::wstring branch;
    GraphicsResult result=GraphicsResult::MissingSettings;
    std::array<int,2> values{};
    std::string data;
};

inline RegistryFps readRegistryFps(Game game,HKEY user=HKEY_CURRENT_USER) {
    const auto paths=graphicsRegistryPaths(game);
    RegistryFps current;
    current.branch=paths.primary;
    const bool starRail=info(game).series==Series::StarRail;
    const auto value=starRail?starRailGraphicsValue:honkaiGraphicsValue;
    const std::span<const wchar_t* const> fields=starRail
        ? std::span<const wchar_t* const>(starRailFpsFields)
        : std::span<const wchar_t* const>(honkaiFpsFields);
    for (const auto& branch:{paths.primary,paths.alternate}) {
        if (branch.empty()) continue;
        HKEY raw{};
        const auto status=RegOpenKeyExW(user,branch.c_str(),0,KEY_QUERY_VALUE,&raw);
        if (status==ERROR_FILE_NOT_FOUND || status==ERROR_PATH_NOT_FOUND) continue;
        if (status!=ERROR_SUCCESS) throw std::system_error(int(status),std::system_category());
        const std::unique_ptr<std::remove_pointer_t<HKEY>,decltype(&RegCloseKey)> settings(raw,RegCloseKey);
        const auto result=readGraphicsValue(settings.get(),value,current.data);
        if (result==GraphicsResult::MissingSettings) continue;
        current.branch=branch;
        current.result=result;
        if (result!=GraphicsResult::Applied) return current;
        current.result=GraphicsResult::InvalidSettings;
        try {
            json::JsonObject object;
            const auto document=graphicsJson(current.data);
            if (document.empty() || !json::JsonObject::TryParse(winrt::to_hstring(document),object)) return current;
            for (size_t i=0;i<fields.size();++i) {
                if (!object.HasKey(fields[i])) return current;
                const auto token=object.Lookup(fields[i]);
                if (token.ValueType()!=json::JsonValueType::Number) return current;
                const auto number=token.GetNumber();
                if (!(number>=INT_MIN && number<=INT_MAX) || number!=int(number)) return current;
                current.values[i]=int(number);
            }
            current.result=GraphicsResult::Applied;
        } catch (const winrt::hresult_error&) {}
        return current;
    }
    return current;
}

inline std::optional<int> nextRegistryFps(Game game,int current,int direction) {
    const auto levels=registryFpsLevels(game);
    if (direction>0) {
        const auto next=std::ranges::upper_bound(levels,current);
        return next==levels.end() ? std::nullopt : std::optional<int>(*next);
    }
    const auto previous=std::ranges::lower_bound(levels,current);
    return previous==levels.begin() ? std::nullopt : std::optional<int>(*std::prev(previous));
}

inline GraphicsResult setRegistryFps(Game game,int fps,HKEY user=HKEY_CURRENT_USER,
        const RegistryFps* confirmed=nullptr) {
    if (!isRegistryGame(game) || !std::ranges::binary_search(registryFpsLevels(game),fps))
        return GraphicsResult::InvalidSettings;
    const auto current=readRegistryFps(game,user);
    if (current.result!=GraphicsResult::Applied) return current.result;
    if (confirmed && (current.branch!=confirmed->branch || current.data!=confirmed->data))
        return GraphicsResult::ChangedSettings;
    const bool starRail=info(game).series==Series::StarRail;
    const auto value=starRail?starRailGraphicsValue:honkaiGraphicsValue;
    HKEY raw{};
    auto status=RegOpenKeyExW(user,current.branch.c_str(),0,KEY_QUERY_VALUE|KEY_SET_VALUE,&raw);
    if (status==ERROR_FILE_NOT_FOUND || status==ERROR_PATH_NOT_FOUND) return GraphicsResult::MissingSettings;
    if (status!=ERROR_SUCCESS) throw std::system_error(int(status),std::system_category());
    const std::unique_ptr<std::remove_pointer_t<HKEY>,decltype(&RegCloseKey)> settings(raw,RegCloseKey);
    std::string original;
    const auto result=readGraphicsValue(settings.get(),value,original);
    if (result!=GraphicsResult::Applied) return result;
    if (original!=current.data) return GraphicsResult::ChangedSettings;
    std::optional<std::string> updated;
    try {
        updated=starRail ? graphicsWithFps(original,fps,starRailFpsFields)
                         : graphicsWithFps(original,fps,honkaiFpsFields);
    }
    catch (const winrt::hresult_error&) { return GraphicsResult::InvalidSettings; }
    if (!updated) return GraphicsResult::InvalidSettings;
    if (*updated!=original) {
        status=RegSetValueExW(settings.get(),value,0,REG_BINARY,
            reinterpret_cast<const BYTE*>(updated->data()),static_cast<DWORD>(updated->size()));
        if (status!=ERROR_SUCCESS) throw std::system_error(int(status),std::system_category());
    }
    return GraphicsResult::Applied;
}
