#pragma once
#ifndef WINVER
#define WINVER 0x0A00
#endif

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <fstream>

namespace windock {

constexpr int BASE_ICON = 40;
constexpr int MAX_ICON = 64;
constexpr int GAP = 8;
constexpr int PAD = 16;
constexpr int DOCK_HEIGHT = 72;
constexpr int HOTZONE_HEIGHT = 3;

constexpr int ID_REFRESH = 1;
constexpr int ID_ANIM = 2;
constexpr int ID_MOUSE_CHECK = 3;
constexpr int ID_GUARD = 4;

struct AppItem {
    std::wstring exeKey;
    std::wstring exePath;
    std::wstring name;
    HICON icon = nullptr;
    std::shared_ptr<Gdiplus::Bitmap> bitmap;
    bool pinned = false;
    std::vector<HWND> windows;
    RECT rect{};
};

extern std::vector<AppItem> g_items;
extern int g_hover;
extern int g_mouseX;
extern bool g_dockVisible;
extern int g_slide;
extern int g_slideTarget;
extern int g_dockLeft;
extern int g_dockTop;
extern HWND g_dock;
extern HWND g_hotzone;
extern HWND g_preview;
extern HINSTANCE g_hInst;
extern std::wstring g_configDir;
extern HWND g_taskbar;
extern bool g_taskbarWasVisible;
extern RECT g_originalWorkArea;
extern HANDLE g_guardProcess;

void RefreshApps();
void UpdateDockLayout();
void RenderDock();
int ItemAt(int x, int y);
void ShowPreview(AppItem& item);
void ClosePreview();
void ShowContextMenu(AppItem& item, POINT screenPoint);
void RevealDock();
void HideDock();
void HideTaskbar();
void RestoreTaskbar();
void StartGuard();
void MonitorGuard();
void CreateDockWindows();
std::wstring ToLower(std::wstring value);
std::wstring GetExePath(HWND hwnd);
std::wstring FileNameOf(const std::wstring& path);
bool IsInterestingWindow(HWND hwnd);
std::wstring ConfigPath(const wchar_t* fileName);
void LoadPinned(std::vector<AppItem>& output);
void SavePinned(const std::vector<AppItem>& items);
}
