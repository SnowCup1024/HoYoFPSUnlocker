#pragma once
#include "../core/common.h"
#include <vector>

inline int roundedHz(DISPLAYCONFIG_RATIONAL rate) {
    if (!rate.Denominator) return 0;
    auto hz=(uint64_t(rate.Numerator)+rate.Denominator/2)/rate.Denominator;
    return hz>=2 && hz<=1000 ? int(hz) : 0;
}

inline int monitorHz(HMONITOR monitor) {
    MONITORINFOEXW info{};
    info.cbSize=sizeof(info);
    if (!GetMonitorInfoW(monitor,&info)) return 0;

    UINT32 count{},modeCount{};
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&count,&modeCount)==ERROR_SUCCESS) {
        std::vector<DISPLAYCONFIG_PATH_INFO> paths(count);
        std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
        if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&count,paths.data(),&modeCount,modes.data(),nullptr)==ERROR_SUCCESS) {
            for (UINT32 i=0;i<count;++i) {
                const auto& path=paths[i];
                DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
                source.header={DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,sizeof(source),path.sourceInfo.adapterId,path.sourceInfo.id};
                if (DisplayConfigGetDeviceInfo(&source.header)!=ERROR_SUCCESS ||
                    !same(source.viewGdiDeviceName,info.szDevice)) continue;
                if (auto hz=roundedHz(path.targetInfo.refreshRate)) return hz;
            }
        }
    }
    // Remote sessions and some drivers expose only the integer display mode.
    DEVMODEW mode{};
    mode.dmSize=sizeof(mode);
    if (!EnumDisplaySettingsW(info.szDevice,ENUM_CURRENT_SETTINGS,&mode) || !(mode.dmFields & DM_DISPLAYFREQUENCY)) return 0;
    return roundedHz({mode.dmDisplayFrequency,1});
}

struct DisplayTarget {
    HMONITOR lastMonitor{};
    ULONGLONG nextQuery{};
    int lastHz=60;

    int resolve(Game game,int configured,HMONITOR monitor,ULONGLONG now,int (*readHz)(HMONITOR)=monitorHz) {
        if (configured || !allowsRefreshRate(game)) {
            nextQuery=0;
            return normalizeFps(game,configured);
        }
        if (monitor && (monitor!=lastMonitor || now>=nextQuery)) {
            int hz=readHz(monitor);
            if (hz>0) lastHz=std::clamp(hz,minimumFps,maximumFps);
            lastMonitor=monitor;
            nextQuery=now+5000;
        }
        return lastHz;
    }
};
