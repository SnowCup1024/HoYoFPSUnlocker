#pragma once
#include "common.h"
#include <winrt/base.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>

inline void shortcut(const fs::path& desktop,const fs::path& tool,Game game,const fs::path& image) {
    if (isRegistryGame(game)) throw std::invalid_argument("This game does not support unlocker shortcuts");
    using Microsoft::WRL::ComPtr;
    ComPtr<IShellLinkW> link; winrt::check_hresult(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)));
    ComPtr<IPersistFile> persist; winrt::check_hresult(link.As(&persist));
    std::wstring arg=std::wstring(L"-")+key(game);
    fs::path publicDir;
    PWSTR shared{};
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_PublicDesktop,0,nullptr,&shared))) {
        publicDir=shared; CoTaskMemFree(shared);
    }
    winrt::check_hresult(link->SetPath(tool.c_str()));
    winrt::check_hresult(link->SetArguments(arg.c_str()));
    winrt::check_hresult(link->SetWorkingDirectory(tool.parent_path().c_str()));
    winrt::check_hresult(link->SetIconLocation(image.c_str(),0));
    // Finish writing the link outside the desktop before publishing it.
    wchar_t tempDir[MAX_PATH]{};
    const auto tempLength=GetTempPathW(MAX_PATH,tempDir);
    if (!tempLength) winrt::throw_last_error();
    if (tempLength>=MAX_PATH) winrt::throw_hresult(HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER));
    wchar_t temp[MAX_PATH]{};
    if (!GetTempFileNameW(tempDir,L"HFU",0,temp)) winrt::throw_last_error();
    struct TempFile { const wchar_t* path; ~TempFile(){ DeleteFileW(path); } } temporary{temp};
    winrt::check_hresult(persist->Save(temp,FALSE));
    for (unsigned i=1;;++i) {
        std::wstring name=clientTitle(game);
        name+=L"【FPS解锁】";
        if (i>1) name+=L" ("+std::to_wstring(i)+L")";
        auto p=desktop/(name+L".lnk");
        bool occupied=fs::exists(p) || fs::exists(desktop/name) || fs::exists(desktop/(name+L".url"));
        if (!publicDir.empty()) {
            std::error_code ec;
            occupied=occupied || fs::exists(publicDir/p.filename(),ec) || fs::exists(publicDir/(name+L".url"),ec) ||
                fs::exists(publicDir/name,ec);
        }
        if (occupied) continue;
        if (MoveFileExW(temp,p.c_str(),MOVEFILE_COPY_ALLOWED)) {
            // Tell the shell about just this item and return while delivery proceeds.
            PIDLIST_ABSOLUTE item{};
            if (SUCCEEDED(SHParseDisplayName(p.c_str(),nullptr,&item,0,nullptr))) {
                SHChangeNotify(SHCNE_CREATE,SHCNF_IDLIST|SHCNF_FLUSHNOWAIT,item,nullptr);
                CoTaskMemFree(item);
            } else {
                SHChangeNotify(SHCNE_CREATE,SHCNF_PATHW|SHCNF_FLUSHNOWAIT,p.c_str(),nullptr);
            }
            return;
        }
        const auto error=GetLastError();
        if (error!=ERROR_ALREADY_EXISTS && error!=ERROR_FILE_EXISTS) winrt::throw_hresult(HRESULT_FROM_WIN32(error));
    }
}
