#pragma once
#include "../ui/settings.h"
#include <shellapi.h>
#include <fstream>

namespace notices {
struct Text {
    const wchar_t* zh;
    const wchar_t* en;
    const wchar_t* operator()(Language lang) const { return tr(lang,zh,en); }
};

inline constexpr Text betterGI{
    L"检测到 BetterGI 截图器。游戏已在运行，本次不调整帧率。如遇问题，请在 BetterGI 中重新启动游戏。",
    L"BetterGI capture detected. The game is running, so FPS stays unchanged. If needed, restart via BetterGI."};
inline constexpr Text nextLaunch{
    L"游戏正在运行，设置将在下次启动游戏时生效。",
    L"The game is running. Your settings will take effect the next time you start the game."};
inline constexpr Text invalidConfig{
    L"无法读取游戏配置，请在主页点击「自动配置」。",
    L"Could not load the game configuration. Select Auto setup in the main window."};
inline constexpr Text missingPath{
    L"未找到游戏程序，请在主页重新选择游戏的 EXE 文件。",
    L"Game executable not found. Select the game EXE file again in the main window."};
inline constexpr Text invalidPath{
    L"无法验证正在运行的游戏路径，本次不调整帧率。",
    L"Could not verify the path of the running game. The frame rate will stay unchanged."};
inline constexpr Text adjustmentFailed{
    L"无法调整帧率，请检查游戏版本和运行日志。",
    L"Could not adjust the frame rate. Check the game version and the run log."};
inline constexpr Text processDenied{
    L"无法访问游戏进程，请检查运行权限。",
    L"Could not access the game process. Check your permissions."};
inline constexpr Text unsupportedVersion{
    L"未找到游戏的帧率设置，请检查游戏版本。",
    L"Could not locate the frame rate setting. Check the game version."};
inline constexpr Text windowTimeout{
    L"等待游戏窗口超时，请确认游戏已正常启动。",
    L"Timed out waiting for the game window. Check that the game started successfully."};
inline constexpr Text missingDll{
    L"无法验证或加载内置帧率组件，请检查临时目录权限或重新下载程序。",
    L"Could not verify or load the built-in FPS component. Check temporary folder permissions or download the app again."};
inline constexpr Text elevationCanceled{
    L"已取消管理员权限请求，本次不调整帧率。",
    L"The administrator permission request was canceled. The frame rate will stay unchanged."};
inline constexpr Text operationFailed{
    L"操作失败，请检查游戏路径、文件权限和配置。",
    L"Operation failed. Check the game path, file permissions and settings."};

inline Text adapterError(int error) {
    switch (error) {
    case 2: return processDenied;
    case 3: return unsupportedVersion;
    case 5: return windowTimeout;
    case 6: return missingDll;
    case 7: return elevationCanceled;
    default: return adjustmentFailed;
    }
}

inline std::wstring forGame(Game game,Language lang,Text message) {
    const auto& spec=info(game);
    std::wstring title=lang==Language::Chinese
        ? std::wstring(L"《")+spec.chinese+(spec.global ? L"》（国际服）" : L"》（国服）")
        : std::wstring(spec.english)+(spec.global ? L" (Global)" : L" (Mainland China)");
    return title+L"\n"+message(lang);
}
} // namespace notices

// Windows uses the sender identity separately from the notification title.
inline bool registerSender(HKEY user,const fs::path& icon) {
    const auto key=std::wstring(L"Software\\Classes\\AppUserModelId\\")+unlockerAppId;
    auto set=[&](const wchar_t* name,const wchar_t* value) {
        return RegSetKeyValueW(user,key.c_str(),name,REG_SZ,value,
            DWORD((wcslen(value)+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
    };
    if (!set(L"DisplayName",unlockerAppId)) return false;
    // The 128 px image in the application's icon group is already PNG encoded.
    auto module=GetModuleHandleW(nullptr);
    auto group=FindResourceW(module,MAKEINTRESOURCEW(103),RT_GROUP_ICON);
    if (!group) return false;
    auto directory=static_cast<PBYTE>(LockResource(LoadResource(module,group)));
    if (!directory) return false;
    int id=LookupIconIdFromDirectoryEx(directory,TRUE,128,128,LR_DEFAULTCOLOR);
    auto image=FindResourceW(module,MAKEINTRESOURCEW(id),RT_ICON);
    if (!image) return false;
    auto bytes=static_cast<const char*>(LockResource(LoadResource(module,image)));
    DWORD size=SizeofResource(module,image);
    if (!bytes || size<8 || memcmp(bytes,"\x89PNG\r\n\x1a\n",8)) return false;
    std::ifstream existing(icon,std::ios::binary);
    std::string data(size,0);
    if (!existing.read(data.data(),size) || memcmp(bytes,data.data(),size) || existing.peek()!=EOF) {
        existing.close();
        std::ofstream output(icon,std::ios::binary);
        output.write(bytes,size);
        output.close();
        if (!output) return false;
    }
    return set(L"IconUri",icon.c_str());
}

inline NOTIFYICONDATAW makeNotification(NOTIFYICONDATAW info,const std::wstring& message) {
    info.uFlags=NIF_INFO;
    info.hBalloonIcon=info.hIcon;
    info.dwInfoFlags=NIIF_NOSOUND | (info.hBalloonIcon ? NIIF_USER|NIIF_LARGE_ICON : NIIF_INFO);
    wcscpy_s(info.szInfoTitle,unlockerAppId);
    wcsncpy_s(info.szInfo,message.c_str(),_TRUNCATE);
    return info;
}
