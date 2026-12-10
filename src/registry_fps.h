#pragma once
#include "config.h"
#include <optional>

inline constexpr wchar_t honkaiGraphicsValue[]=L"GENERAL_DATA_V2_PersonalGraphicsSettingV2_h3480068519";
inline constexpr wchar_t starRailGraphicsValue[]=L"GraphicsSettings_Model_h2986158309";
inline constexpr std::array honkaiFpsFields{L"TargetFrameRateForInLevel",L"TargetFrameRateForOthers"};
inline constexpr std::array starRailFpsFields{L"FPS"};

// Validate the entire document, then replace only the top-level FPS tokens.
// Unity stores this as UTF-8 REG_BINARY, sometimes with a terminal NUL.
template<size_t count>
inline std::optional<std::string> graphicsWithFps(const std::string& original,int fps,
        const std::array<const wchar_t*,count>& fields) {
    size_t first=original.starts_with("\xef\xbb\xbf") ? 3 : 0;
    size_t end=original.find_last_not_of('\0');
    if (end==std::string::npos || end<first) return std::nullopt;
    ++end;
    json::JsonObject parsed;
    if (!json::JsonObject::TryParse(winrt::to_hstring(
            std::string_view(original).substr(first,end-first)),parsed)) return std::nullopt;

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

enum class GraphicsResult { Applied, MissingSettings, InvalidSettings };

template<size_t count>
inline GraphicsResult updateGraphicsFps(HKEY user,const std::wstring& branch,const wchar_t* value,
        int fps,const std::array<const wchar_t*,count>& fields) {
    HKEY settings{};
    auto status=RegOpenKeyExW(user,branch.c_str(),0,KEY_QUERY_VALUE|KEY_SET_VALUE,&settings);
    if (status==ERROR_FILE_NOT_FOUND || status==ERROR_PATH_NOT_FOUND) return GraphicsResult::MissingSettings;
    if (status!=ERROR_SUCCESS) throw std::system_error(int(status),std::system_category());
    struct CloseKey { HKEY key; ~CloseKey(){ RegCloseKey(key); } } close{settings};
    DWORD bytes{};
    status=RegGetValueW(settings,nullptr,value,RRF_RT_REG_BINARY,nullptr,nullptr,&bytes);
    if (status==ERROR_FILE_NOT_FOUND) return GraphicsResult::MissingSettings;
    if (status==ERROR_UNSUPPORTED_TYPE) return GraphicsResult::InvalidSettings;
    if (status!=ERROR_SUCCESS) throw std::system_error(int(status),std::system_category());
    if (!bytes || bytes>1024*1024) return GraphicsResult::InvalidSettings;
    std::string original(bytes,'\0');
    status=RegGetValueW(settings,nullptr,value,RRF_RT_REG_BINARY,nullptr,original.data(),&bytes);
    if (status!=ERROR_SUCCESS) throw std::system_error(int(status),std::system_category());
    original.resize(bytes);
    std::optional<std::string> updated;
    try { updated=graphicsWithFps(original,fps,fields); }
    catch (const winrt::hresult_error&) { return GraphicsResult::InvalidSettings; }
    if (!updated) return GraphicsResult::InvalidSettings;
    if (*updated!=original) {
        status=RegSetValueExW(settings,value,0,REG_BINARY,
            reinterpret_cast<const BYTE*>(updated->data()),static_cast<DWORD>(updated->size()));
        if (status!=ERROR_SUCCESS) throw std::system_error(int(status),std::system_category());
    }
    return GraphicsResult::Applied;
}

inline GraphicsResult setRegistryFps(Game game,int fps,HKEY user=HKEY_CURRENT_USER) {
    if (!isRegistryGame(game) || !validFps(game,fps)) return GraphicsResult::InvalidSettings;
    const auto paths=graphicsRegistryPaths(game);
    for (const auto& branch:{paths.primary,paths.alternate}) {
        if (branch.empty()) continue;
        const auto result=info(game).series==Series::StarRail
            ? updateGraphicsFps(user,branch,starRailGraphicsValue,fps,starRailFpsFields)
            : updateGraphicsFps(user,branch,honkaiGraphicsValue,fps,honkaiFpsFields);
        if (result!=GraphicsResult::MissingSettings) return result;
    }
    return GraphicsResult::MissingSettings;
}
