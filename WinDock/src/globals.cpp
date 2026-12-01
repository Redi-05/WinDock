#include "common.hpp"

namespace windock {

std::vector<AppItem> g_items;
int g_hover = -1;
int g_mouseX = -1;
bool g_dockVisible = false;
int g_slide = DOCK_HEIGHT + 8;
int g_slideTarget = DOCK_HEIGHT + 8;
int g_dockLeft = 0;
int g_dockTop = 0;
HWND g_dock = nullptr;
HWND g_hotzone = nullptr;
HWND g_preview = nullptr;
HINSTANCE g_hInst = nullptr;
std::wstring g_configDir;
HWND g_taskbar = nullptr;
bool g_taskbarWasVisible = true;
RECT g_originalWorkArea{};
HANDLE g_guardProcess = nullptr;

std::wstring ToLower(std::wstring value) {
    for (wchar_t& c : value) {
        c = (wchar_t)towlower(c);
    }
    return value;
}

std::wstring GetExePath(HWND hwnd) {
    if (!hwnd) return L"";

    DWORD processId = 0;
    GetWindowThreadProcessId(hwnd, &processId);
    if (!processId) return L"";

    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process) return L"";

    wchar_t path[MAX_PATH] = {};
    DWORD size = MAX_PATH;

    std::wstring result;
    if (QueryFullProcessImageNameW(process, 0, path, &size)) {
        result = path;
    }

    CloseHandle(process);
    return result;
}

std::wstring FileNameOf(const std::wstring& path) {
    size_t position = path.find_last_of(L"\\/");
    if (position == std::wstring::npos) return path;
    return path.substr(position + 1);
}

bool IsInterestingWindow(HWND hwnd) {
    if (!hwnd || !IsWindowVisible(hwnd)) return false;

    LONG_PTR styles = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (styles & WS_EX_TOOLWINDOW) return false;

    BOOL cloaked = FALSE;
    DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
    if (cloaked) return false;

    wchar_t title[256] = {};
    GetWindowTextW(hwnd, title, 256);
    return title[0] != L'\0';
}

}