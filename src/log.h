#pragma once
#include "common.h"
#include <cstdio>
#include <vector>
#include <winrt/base.h>

class RunLog {
    Handle file;
    fs::path notificationFile;

    static void formatTime(char (&buffer)[32]) noexcept {
        SYSTEMTIME now{};
        GetLocalTime(&now);
        sprintf_s(buffer,"%04u-%02u-%02u %02u:%02u:%02u.%03u",
            unsigned(now.wYear),unsigned(now.wMonth),unsigned(now.wDay),unsigned(now.wHour),
            unsigned(now.wMinute),unsigned(now.wSecond),unsigned(now.wMilliseconds));
    }

public:
    void open(const fs::path& directory) noexcept {
        try {
            notificationFile=directory/L"notifications.log";
            std::error_code error;
            fs::create_directories(directory,error);
            if (error) return;
            Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\HoYoFPSUnlocker.Log.v1"));
            if (!lock) return;
            auto wait=WaitForSingleObject(lock.get(),1000);
            if (wait!=WAIT_OBJECT_0 && wait!=WAIT_ABANDONED) return;
            struct Unlock { HANDLE lock; ~Unlock(){ ReleaseMutex(lock); } } unlock{lock.get()};
            FILETIME time{};
            GetSystemTimePreciseAsFileTime(&time);
            ULARGE_INTEGER ticks{};
            ticks.LowPart=time.dwLowDateTime;
            ticks.HighPart=time.dwHighDateTime;
            wchar_t name[64]{};
            swprintf_s(name,L"run-%020llu-%010lu.log",ticks.QuadPart,GetCurrentProcessId());
            auto path=directory/name;
            file.reset(CreateFileW(path.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_DELETE,
                nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_WRITE_THROUGH,nullptr));
            if (file.get()==INVALID_HANDLE_VALUE) { file.reset(); return; }
            std::vector<fs::path> logs;
            for (const auto& entry:fs::directory_iterator(directory)) {
                const auto filename=entry.path().filename().wstring();
                if (filename.size()==39 && filename.starts_with(L"run-") && filename[24]==L'-' &&
                    filename.ends_with(L".log") && entry.is_regular_file() &&
                    filename.find_first_not_of(L"0123456789",4)==24 &&
                    filename.find_first_not_of(L"0123456789",25)==35) logs.push_back(entry.path());
            }
            std::ranges::sort(logs);
            size_t retained=logs.size();
            for (const auto& old:logs) {
                if (retained<=10) break;
                if (old!=path && fs::remove(old,error)) --retained;
            }
        } catch (...) {}
    }
    void write(const char* message,unsigned long code=0) const noexcept {
        if (!file) return;
        char time[32]{};
        formatTime(time);
        char line[432]{};
        const int length=_snprintf_s(line,_TRUNCATE,
            "%s  %.320s  code=%lu (0x%08lX)\r\n",time,message,code,code);
        if (length>0) {
            DWORD written{};
            WriteFile(file.get(),line,DWORD(length),&written,nullptr);
        }
    }

    void recordNotification(std::wstring_view title,std::wstring_view message) const noexcept {
        if (notificationFile.empty()) return;
        try {
            char time[32]{};
            formatTime(time);
            const auto line=std::string(time)+"  ["+winrt::to_string(title)+"]  "+winrt::to_string(message)+"\r\n";
            // Append the complete entry in one write, including when setup and tray are both running.
            Handle archive(CreateFileW(notificationFile.c_str(),FILE_APPEND_DATA,
                FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_ALWAYS,
                FILE_ATTRIBUTE_NORMAL|FILE_FLAG_WRITE_THROUGH,nullptr));
            if (archive.get()==INVALID_HANDLE_VALUE) return;
            DWORD written{};
            WriteFile(archive.get(),line.data(),static_cast<DWORD>(line.size()),&written,nullptr);
        } catch (...) {}
    }
};
