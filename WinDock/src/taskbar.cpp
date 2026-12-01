#include "common.hpp"

namespace windock {

void HideTaskbar() {
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &g_originalWorkArea, 0);
    StartGuard();

    g_taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);

    if (g_taskbar) {
        g_taskbarWasVisible = IsWindowVisible(g_taskbar) != FALSE;

        if (g_taskbarWasVisible) {
            ShowWindow(g_taskbar, SW_HIDE);
        }
    }

    MONITORINFO monitorInfo = {};
    monitorInfo.cbSize = sizeof(monitorInfo);

    if (GetMonitorInfoW(MonitorFromWindow(nullptr, MONITOR_DEFAULTTOPRIMARY), &monitorInfo)) {
        SystemParametersInfoW(SPI_SETWORKAREA, 0, &monitorInfo.rcMonitor,
                              SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
    }
}

void RestoreTaskbar() {
    if (g_taskbar && IsWindow(g_taskbar) && g_taskbarWasVisible) {
        ShowWindow(g_taskbar, SW_SHOW);
    }

    SystemParametersInfoW(SPI_SETWORKAREA, 0, &g_originalWorkArea,
                          SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
}

void StartGuard() {
    wchar_t executablePath[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, executablePath, ARRAYSIZE(executablePath));

    wchar_t commandLine[1024] = {};
    swprintf_s(
        commandLine,
        L"\"%s\" --guard %lu %ld %ld %ld %ld",
        executablePath,
        GetCurrentProcessId(),
        g_originalWorkArea.left,
        g_originalWorkArea.top,
        g_originalWorkArea.right,
        g_originalWorkArea.bottom);

    STARTUPINFOW startupInfo = {};
    startupInfo.cb = sizeof(startupInfo);

    PROCESS_INFORMATION processInfo = {};

    if (CreateProcessW(nullptr, commandLine, nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                       &startupInfo, &processInfo)) {
        g_guardProcess = processInfo.hProcess;
        CloseHandle(processInfo.hThread);
    }
}

void MonitorGuard() {
    if (!g_guardProcess) return;

    if (WaitForSingleObject(g_guardProcess, 0) == WAIT_OBJECT_0) {
        CloseHandle(g_guardProcess);
        g_guardProcess = nullptr;
        StartGuard();
    }
}

}
