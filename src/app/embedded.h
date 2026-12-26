#pragma once
#include "../core/common.h"
#include <objbase.h>
#include <span>
#include <vector>

inline std::span<const BYTE> embeddedGenshin(HMODULE module) {
    auto resource=FindResourceW(module,MAKEINTRESOURCEW(105),RT_RCDATA);
    if (!resource) return {};
    auto bytes=static_cast<const BYTE*>(LockResource(LoadResource(module,resource)));
    return bytes ? std::span<const BYTE>(bytes,SizeofResource(module,resource)) : std::span<const BYTE>{};
}

// Keep the verified file open without write/delete sharing until Windows
// has finished using the module. Never load a pre-existing sibling DLL.
inline Handle lockVerifiedFile(const fs::path& path,std::span<const BYTE> expected) {
    Handle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    if (expected.empty() || !GetFileInformationByHandle(file.get(),&info) ||
        (info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) || info.nNumberOfLinks!=1 ||
        info.nFileSizeHigh || info.nFileSizeLow!=expected.size()) return {};
    std::vector<BYTE> bytes(expected.size());
    DWORD count{};
    if (!ReadFile(file.get(),bytes.data(),info.nFileSizeLow,&count,nullptr) ||
        count!=expected.size() || !std::ranges::equal(bytes,expected)) return {};
    return file;
}

struct TemporaryComponent {
    fs::path path;
    Handle directory,file;
    TemporaryComponent()=default;
    TemporaryComponent(const TemporaryComponent&)=delete;
    ~TemporaryComponent() {
        file.reset();
        if (path.empty()) return;
        // The game's worker may still be releasing its last module reference.
        for (int attempt=0;attempt<10 && !DeleteFileW(path.c_str());++attempt) {
            const auto error=GetLastError();
            if (error!=ERROR_SHARING_VIOLATION && error!=ERROR_ACCESS_DENIED) break;
            Sleep(25);
        }
    }
    bool prepare(const fs::path& folder,std::span<const BYTE> bytes) {
        if (!path.empty() || bytes.empty() || bytes.size()>MAXDWORD || !folder.is_absolute()) return false;
        directory.reset(CreateFileW(folder.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
            nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr));
        wchar_t canonical[MAX_PATH]{};
        auto length=GetFinalPathNameByHandleW(directory.get(),canonical,MAX_PATH,FILE_NAME_NORMALIZED);
        if (!length || length>=MAX_PATH || wcsncmp(canonical,L"\\\\?\\",4) || canonical[5]!=L':') return false;
        GUID id{};
        wchar_t name[40]{};
        if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,name,40)) return false;
        auto candidate=fs::path(canonical+4)/(std::wstring(L"HoYoFPSUnlocker-")+name+L".dll");
        Handle output(CreateFileW(candidate.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
        if (output.get()==INVALID_HANDLE_VALUE) return false;
        path=std::move(candidate);
        DWORD written{};
        if (!WriteFile(output.get(),bytes.data(),DWORD(bytes.size()),&written,nullptr) || written!=bytes.size()) return false;
        output.reset();
        file=lockVerifiedFile(path,bytes);
        return bool(file);
    }
};
