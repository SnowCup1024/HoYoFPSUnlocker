#pragma once
#include "../ui/settings.h"
#include <shellapi.h>
#include <fstream>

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
