
// WinDock - dock minimaliste pour Windows 11
// v0.1.1 : corrections de compilation MSVC.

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
#include <shellapi.h>
#include <dwmapi.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "dwmapi.lib")

static const wchar_t DOCK_CLASS[] = L"WinDockDock";
static const wchar_t HOTZONE_CLASS[] = L"WinDockHotzone";
static const wchar_t PREVIEW_CLASS[] = L"WinDockPreview";

static const int BASE_ICON = 40;
static const int GAP = 10;
static const int PAD = 18;
static const int DOCK_HEIGHT = 68;
static const int HOTZONE_HEIGHT = 3;

struct DockItem {
    std::wstring exeKey;
    std::wstring exePath;
    std::wstring name;
    HICON icon = nullptr;
    bool pinned = false;
    std::vector<HWND> windows;
    RECT rect{};
};

struct PreviewThumb {
    HWND source = nullptr;
    HTHUMBNAIL handle = nullptr;
    RECT dest{};
};

static HINSTANCE g_hInst = nullptr;
static HWND g_dock = nullptr;
static HWND g_hotzone = nullptr;
static HWND g_preview = nullptr;
static std::vector<DockItem> g_items;
static std::unordered_map<std::wstring, HICON> g_iconCache;
static std::wstring g_configDir;
static int g_hover = -1;
static int g_mouseX = -1;
static bool g_dockVisible = false;
static int g_slide = 0;
static bool g_taskbarWasVisible = false;
static HWND g_taskbar = nullptr;
static std::vector<PreviewThumb> g_thumbs;

static std::wstring ToLower(std::wstring value) {
    std::transform(value.begin(), value.end(), value.begin(), ::towlower);
    return value;
}

static std::wstring GetExePath(HWND hwnd) {
    DWORD processId = 0;
    GetWindowThreadProcessId(hwnd, &processId);
    if (!processId) return L"";

    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process) return L"";

    wchar_t path[MAX_PATH * 2] = {};
    DWORD pathLength = ARRAYSIZE(path);
    std::wstring result;

    if (QueryFullProcessImageNameW(process, 0, path, &pathLength)) {
        result = path;
    }

    CloseHandle(process);
    return result;
}

static std::wstring FileNameOf(const std::wstring& path) {
    size_t position = path.find_last_of(L"\\/");
    return position == std::wstring::npos ? path : path.substr(position + 1);
}

static HICON GetIconFor(HWND hwnd, const std::wstring& exePath) {
    HICON icon = nullptr;

    if (hwnd) {
        icon = (HICON)SendMessageW(hwnd, WM_GETICON, ICON_BIG, 0);
        if (!icon) icon = (HICON)SendMessageW(hwnd, WM_GETICON, ICON_SMALL2, 0);
        if (!icon) icon = (HICON)SendMessageW(hwnd, WM_GETICON, ICON_SMALL, 0);
        if (!icon) icon = (HICON)GetClassLongPtrW(hwnd, GCLP_HICON);
        if (!icon) icon = (HICON)GetClassLongPtrW(hwnd, GCLP_HICONSM);
    }

    if (!icon && !exePath.empty()) {
        HICON largeIcon = nullptr;
        HICON smallIcon = nullptr;

        if (ExtractIconExW(exePath.c_str(), 0, &largeIcon, &smallIcon, 1) > 0) {
            icon = largeIcon ? largeIcon : smallIcon;
        }
    }

    return icon;
}

static bool IsInterestingWindow(HWND hwnd) {
    if (!IsWindowVisible(hwnd)) return false;
    if (GetAncestor(hwnd, GA_ROOT) != hwnd) return false;

    LONG_PTR extendedStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (extendedStyle & WS_EX_TOOLWINDOW) return false;

    wchar_t title[512] = {};
    GetWindowTextW(hwnd, title, ARRAYSIZE(title));
    if (!title[0]) return false;

    BOOL cloaked = FALSE;
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked) {
        return false;
    }

    return true;
}

static std::wstring ConfigPath(const wchar_t* fileName) {
    return g_configDir + L"\\" + fileName;
}

static void LoadPinned(std::vector<DockItem>& output) {
    std::wifstream file(ConfigPath(L"pinned.txt"));
    if (!file) return;

    std::wstring line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == L'#' || line[0] == L';') continue;
        if (line.size() < 3) continue;

        DockItem item;
        item.exePath = line;
        item.exeKey = ToLower(line);
        item.name = FileNameOf(line);
        item.pinned = true;
        output.push_back(item);
    }
}

static void RebuildItems() {
    std::unordered_map<std::wstring, std::vector<HWND>> running;

    EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        auto* runningWindows = (std::unordered_map<std::wstring, std::vector<HWND>>*)lParam;

        if (!IsInterestingWindow(hwnd)) return TRUE;
        if (hwnd == g_dock || hwnd == g_hotzone || hwnd == g_preview) return TRUE;

        std::wstring exePath = GetExePath(hwnd);
        if (exePath.empty()) return TRUE;

        std::wstring exeKey = ToLower(exePath);
        (*runningWindows)[exeKey].push_back(hwnd);
        return TRUE;
    }, (LPARAM)&running);

    std::vector<DockItem> nextItems;
    LoadPinned(nextItems);

    for (auto& entry : running) {
        const std::wstring& exeKey = entry.first;
        std::vector<HWND>& windows = entry.second;

        DockItem* existing = nullptr;
        for (auto& item : nextItems) {
            if (item.exeKey == exeKey) {
                existing = &item;
                break;
            }
        }

        if (!existing) {
            DockItem item;
            item.exePath = GetExePath(windows.front());
            item.exeKey = exeKey;
            item.name = FileNameOf(item.exePath);
            item.pinned = false;
            nextItems.push_back(item);
            existing = &nextItems.back();
        }

        existing->windows = windows;
    }

    for (auto& item : nextItems) {
        auto cached = g_iconCache.find(item.exeKey);
        if (cached != g_iconCache.end()) {
            item.icon = cached->second;
        }

        if (!item.icon && !item.windows.empty()) {
            item.icon = GetIconFor(item.windows.front(), item.exePath);
        }

        if (!item.icon && !item.exePath.empty()) {
            item.icon = GetIconFor(nullptr, item.exePath);
        }

        if (item.icon) {
            g_iconCache[item.exeKey] = item.icon;
        }
    }

    std::stable_sort(nextItems.begin(), nextItems.end(), [](const DockItem& left, const DockItem& right) {
        if (left.pinned != right.pinned) return left.pinned;
        return _wcsicmp(left.name.c_str(), right.name.c_str()) < 0;
    });

    g_items = std::move(nextItems);
}

static int IconSizeFor(int iconCenter, int mouseX) {
    if (mouseX < 0) return BASE_ICON;

    int distance = iconCenter - mouseX;
    if (distance < 0) distance = -distance;

    double sigma = 85.0;
    double influence = std::exp(-(distance * distance) / (2.0 * sigma * sigma));
    double scale = 1.0 + 0.75 * influence;

    return (int)std::lround(BASE_ICON * scale);
}

static void UpdateLayout() {
    if (g_items.empty()) {
        SetWindowPos(g_dock, nullptr, 0, 0, 1, 1, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        return;
    }

    int cursorX = PAD;
    std::vector<int> iconSizes;
    iconSizes.reserve(g_items.size());

    for (size_t index = 0; index < g_items.size(); ++index) {
        int iconCenter = cursorX + BASE_ICON / 2;
        iconSizes.push_back(IconSizeFor(iconCenter, g_mouseX));
        cursorX += BASE_ICON + GAP;
    }

    int contentWidth = cursorX - GAP;
    int dockWidth = contentWidth + PAD * 2;
    int dockHeight = DOCK_HEIGHT;

    RECT workArea = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);

    int dockLeft = (int)workArea.left + (((int)workArea.right - (int)workArea.left) - dockWidth) / 2;
    int dockTop = (int)workArea.bottom - dockHeight + g_slide;

    SetWindowPos(g_dock, nullptr, dockLeft, dockTop, dockWidth, dockHeight, SWP_NOZORDER | SWP_NOACTIVATE);

    int itemX = PAD;
    for (size_t index = 0; index < g_items.size(); ++index) {
        int provisionalSize = iconSizes[index];
        int provisionalCenter = itemX + provisionalSize / 2;
        int finalSize = IconSizeFor(provisionalCenter, g_mouseX);

        g_items[index].rect.left = itemX;
        g_items[index].rect.right = itemX + finalSize;
        g_items[index].rect.top = (dockHeight - finalSize) / 2;
        g_items[index].rect.bottom = g_items[index].rect.top + finalSize;

        itemX += finalSize + GAP;
    }
}

static int ItemAt(int x, int y) {
    for (size_t index = 0; index < g_items.size(); ++index) {
        RECT itemRect = g_items[index].rect;
        InflateRect(&itemRect, 6, 10);

        POINT point = {x, y};
        if (PtInRect(&itemRect, point)) return (int)index;
    }

    return -1;
}

static void ClosePreview() {
    for (auto& thumbnail : g_thumbs) {
        if (thumbnail.handle) {
            DwmUnregisterThumbnail(thumbnail.handle);
        }
    }

    g_thumbs.clear();

    if (g_preview) {
        DestroyWindow(g_preview);
        g_preview = nullptr;
    }
}

static LRESULT CALLBACK PreviewProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC deviceContext = BeginPaint(hwnd, &paint);

        RECT clientRect;
        GetClientRect(hwnd, &clientRect);

        HBRUSH backgroundBrush = CreateSolidBrush(RGB(22, 22, 26));
        FillRect(deviceContext, &clientRect, backgroundBrush);
        DeleteObject(backgroundBrush);

        HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(70, 70, 78));
        HGDIOBJ oldPen = SelectObject(deviceContext, borderPen);
        HGDIOBJ oldBrush = SelectObject(deviceContext, GetStockObject(NULL_BRUSH));

        RoundRect(deviceContext, 0, 0, clientRect.right, clientRect.bottom, 18, 18);

        SelectObject(deviceContext, oldPen);
        SelectObject(deviceContext, oldBrush);
        DeleteObject(borderPen);

        EndPaint(hwnd, &paint);
        return 0;
    }

    case WM_DESTROY: {
        for (auto& thumbnail : g_thumbs) {
            if (thumbnail.handle) {
                DwmUnregisterThumbnail(thumbnail.handle);
            }
        }

        g_thumbs.clear();
        g_preview = nullptr;
        return 0;
    }
    }

    return DefWindowProcW(hwnd, message, wParam, lParam);
}

static void ShowPreview(DockItem& item) {
    ClosePreview();
    if (item.windows.empty()) return;

    size_t previewCount = item.windows.size() < 6 ? item.windows.size() : 6;
    int cardWidth = 220;
    int cardGap = 10;
    int previewWidth = (int)previewCount * cardWidth + (int)(previewCount - 1) * cardGap + 20;
    int previewHeight = 160;

    RECT dockRect;
    GetWindowRect(g_dock, &dockRect);

    int itemCenter = dockRect.left + item.rect.left + (item.rect.right - item.rect.left) / 2;
    int previewLeft = itemCenter - previewWidth / 2;
    int previewTop = dockRect.top - previewHeight - 10;

    RECT workArea = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);

    if (previewLeft < (int)workArea.left + 8) {
        previewLeft = (int)workArea.left + 8;
    }

    if (previewLeft + previewWidth > (int)workArea.right - 8) {
        previewLeft = (int)workArea.right - previewWidth - 8;
    }

    g_preview = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        PREVIEW_CLASS,
        L"",
        WS_POPUP,
        previewLeft, previewTop, previewWidth, previewHeight,
        nullptr, nullptr, g_hInst, nullptr);

    if (!g_preview) return;

    SetWindowPos(g_preview, HWND_TOPMOST, previewLeft, previewTop, previewWidth, previewHeight,
                 SWP_SHOWWINDOW | SWP_NOACTIVATE);

    int thumbnailX = 10;
    for (size_t index = 0; index < previewCount; ++index) {
        HWND sourceWindow = item.windows[index];
        HTHUMBNAIL thumbnailHandle = nullptr;

        if (FAILED(DwmRegisterThumbnail(g_preview, sourceWindow, &thumbnailHandle))) {
            continue;
        }

        PreviewThumb thumbnail;
        thumbnail.source = sourceWindow;
        thumbnail.handle = thumbnailHandle;
        thumbnail.dest.left = thumbnailX;
        thumbnail.dest.top = 10;
        thumbnail.dest.right = thumbnailX + cardWidth;
        thumbnail.dest.bottom = previewHeight - 10;

        DWM_THUMBNAIL_PROPERTIES properties = {};
        properties.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_SOURCECLIENTAREAONLY;
        properties.rcDestination = thumbnail.dest;
        properties.fVisible = TRUE;
        properties.fSourceClientAreaOnly = FALSE;

        DwmUpdateThumbnailProperties(thumbnailHandle, &properties);
        g_thumbs.push_back(thumbnail);

        thumbnailX += cardWidth + cardGap;
    }
}

static void TogglePin(DockItem& item) {
    std::wstring pinnedFilePath = ConfigPath(L"pinned.txt");
    std::vector<std::wstring> pinnedPaths;

    std::wifstream inputFile(pinnedFilePath);
    std::wstring line;

    while (std::getline(inputFile, line)) {
        if (!line.empty() && ToLower(line) != item.exeKey) {
            pinnedPaths.push_back(line);
        }
    }
    inputFile.close();

    if (!item.pinned) {
        pinnedPaths.push_back(item.exePath);
    }

    std::wofstream outputFile(pinnedFilePath, std::ios::trunc);
    for (auto& pinnedPath : pinnedPaths) {
        outputFile << pinnedPath << L"\n";
    }

    RebuildItems();
    UpdateLayout();
    InvalidateRect(g_dock, nullptr, TRUE);
}

static void ShowContextMenu(DockItem& item, POINT screenPoint) {
    HMENU contextMenu = CreatePopupMenu();
    int commandId = 0;

    if (!item.windows.empty()) {
        AppendMenuW(contextMenu, MF_STRING, ++commandId, L"Activer");
        AppendMenuW(contextMenu, MF_STRING, ++commandId, L"Minimiser");
        AppendMenuW(contextMenu, MF_STRING, ++commandId, L"Maximiser / restaurer");
        AppendMenuW(contextMenu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(contextMenu, MF_STRING, ++commandId, L"Fermer toutes les fenetres");
    }

    if (!item.exePath.empty()) {
        AppendMenuW(contextMenu, MF_STRING, ++commandId, L"Ouvrir une nouvelle instance");
    }

    AppendMenuW(contextMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(contextMenu, MF_STRING, ++commandId, item.pinned ? L"Retirer du dock" : L"Epingler au dock");

    UINT selectedCommand = TrackPopupMenu(
        contextMenu,
        TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NOANIMATION,
        screenPoint.x,
        screenPoint.y,
        0,
        g_dock,
        nullptr);

    DestroyMenu(contextMenu);

    if (!selectedCommand) return;

    int action = (int)selectedCommand - 1;

    if (!item.windows.empty()) {
        HWND targetWindow = item.windows.front();

        if (action == 0) {
            ShowWindow(targetWindow, SW_RESTORE);
            SetForegroundWindow(targetWindow);
        } else if (action == 1) {
            ShowWindow(targetWindow, SW_MINIMIZE);
        } else if (action == 2) {
            if (IsZoomed(targetWindow)) {
                ShowWindow(targetWindow, SW_RESTORE);
            } else {
                ShowWindow(targetWindow, SW_MAXIMIZE);
            }
        } else if (action == 3) {
            for (HWND window : item.windows) {
                PostMessageW(window, WM_CLOSE, 0, 0);
            }
        }
    }

    if (!item.exePath.empty()) {
        if (action == 4) {
            ShellExecuteW(nullptr, L"open", item.exePath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        } else if (action == 5) {
            TogglePin(item);
        }
    }
}

static void RevealDock() {
    if (g_dockVisible) return;

    RebuildItems();
    UpdateLayout();

    g_dockVisible = true;
    g_slide = DOCK_HEIGHT + 8;

    SetWindowPos(g_dock, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOACTIVATE);

    SetTimer(g_dock, 2, 10, nullptr);
}

static void HideDock() {
    if (!g_dockVisible) return;

    ClosePreview();
    SetTimer(g_dock, 3, 10, nullptr);
}

static LRESULT CALLBACK DockProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        SetTimer(hwnd, 1, 2000, nullptr);
        return 0;

    case WM_TIMER:
        if (wParam == 1) {
            RebuildItems();
            UpdateLayout();
            InvalidateRect(hwnd, nullptr, TRUE);
        } else if (wParam == 2) {
            g_slide -= (g_slide / 4) > 8 ? (g_slide / 4) : 8;

            if (g_slide <= 0) {
                g_slide = 0;
                KillTimer(hwnd, 2);
            }

            UpdateLayout();
        } else if (wParam == 3) {
            int remaining = DOCK_HEIGHT + 8 - g_slide;
            g_slide += (remaining / 4) > 8 ? (remaining / 4) : 8;

            if (g_slide >= DOCK_HEIGHT + 8) {
                KillTimer(hwnd, 3);
                g_dockVisible = false;
                ShowWindow(hwnd, SW_HIDE);
            }

            UpdateLayout();
        }

        return 0;

    case WM_MOUSEMOVE: {
        int mouseX = GET_X_LPARAM(lParam);
        int mouseY = GET_Y_LPARAM(lParam);

        g_mouseX = mouseX;
        UpdateLayout();
        InvalidateRect(hwnd, nullptr, TRUE);

        TRACKMOUSEEVENT trackEvent = {};
        trackEvent.cbSize = sizeof(trackEvent);
        trackEvent.dwFlags = TME_LEAVE;
        trackEvent.hwndTrack = hwnd;
        TrackMouseEvent(&trackEvent);

        int hoveredItem = ItemAt(mouseX, mouseY);

        if (hoveredItem != g_hover) {
            g_hover = hoveredItem;
            ClosePreview();

            if (hoveredItem >= 0 && !g_items[hoveredItem].windows.empty()) {
                ShowPreview(g_items[hoveredItem]);
            }
        }

        return 0;
    }

    case WM_MOUSELEAVE:
        g_mouseX = -1;
        g_hover = -1;
        ClosePreview();
        UpdateLayout();
        InvalidateRect(hwnd, nullptr, TRUE);
        HideDock();
        return 0;

    case WM_LBUTTONUP: {
        int clickedItem = ItemAt(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        if (clickedItem < 0) return 0;

        DockItem& item = g_items[clickedItem];

        if (item.windows.empty()) {
            if (!item.exePath.empty()) {
                ShellExecuteW(nullptr, L"open", item.exePath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }

            return 0;
        }

        HWND targetWindow = item.windows.front();

        if (IsIconic(targetWindow) || GetForegroundWindow() != targetWindow) {
            ShowWindow(targetWindow, SW_RESTORE);
            SetForegroundWindow(targetWindow);
        } else {
            ShowWindow(targetWindow, SW_MINIMIZE);
        }

        return 0;
    }

    case WM_RBUTTONUP: {
        int clickedItem = ItemAt(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        if (clickedItem < 0) return 0;

        POINT screenPoint = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ClientToScreen(hwnd, &screenPoint);

        ShowContextMenu(g_items[clickedItem], screenPoint);
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC deviceContext = BeginPaint(hwnd, &paint);

        RECT clientRect;
        GetClientRect(hwnd, &clientRect);

        HDC memoryContext = CreateCompatibleDC(deviceContext);
        HBITMAP memoryBitmap = CreateCompatibleBitmap(deviceContext, clientRect.right, clientRect.bottom);
        HGDIOBJ oldBitmap = SelectObject(memoryContext, memoryBitmap);

        HBRUSH transparentBrush = CreateSolidBrush(RGB(255, 0, 255));
        RECT fullRect = {0, 0, clientRect.right, clientRect.bottom};
        FillRect(memoryContext, &fullRect, transparentBrush);
        DeleteObject(transparentBrush);

        RECT dockRect = {0, 4, clientRect.right, clientRect.bottom - 4};
        HBRUSH backgroundBrush = CreateSolidBrush(RGB(24, 24, 28));
        HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(58, 58, 66));

        HGDIOBJ oldBrush = SelectObject(memoryContext, backgroundBrush);
        HGDIOBJ oldPen = SelectObject(memoryContext, borderPen);

        RoundRect(memoryContext, dockRect.left, dockRect.top, dockRect.right, dockRect.bottom, 36, 36);

        SelectObject(memoryContext, oldBrush);
        SelectObject(memoryContext, oldPen);

        DeleteObject(backgroundBrush);
        DeleteObject(borderPen);

        for (size_t index = 0; index < g_items.size(); ++index) {
            DockItem& item = g_items[index];
            int iconSize = item.rect.right - item.rect.left;

            if (item.icon) {
                DrawIconEx(memoryContext, item.rect.left, item.rect.top, item.icon,
                           iconSize, iconSize, 0, nullptr, DI_NORMAL);
            } else {
                HBRUSH fallbackBrush = CreateSolidBrush(RGB(85, 85, 95));
                HGDIOBJ oldFallbackBrush = SelectObject(memoryContext, fallbackBrush);

                Ellipse(memoryContext, item.rect.left, item.rect.top, item.rect.right, item.rect.bottom);

                SelectObject(memoryContext, oldFallbackBrush);
                DeleteObject(fallbackBrush);
            }

            if ((int)index == g_hover) {
                int centerX = (item.rect.left + item.rect.right) / 2;

                HBRUSH activeBrush = CreateSolidBrush(RGB(255, 255, 255));
                HGDIOBJ oldActiveBrush = SelectObject(memoryContext, activeBrush);

                Ellipse(memoryContext, centerX - 3, clientRect.bottom - 12, centerX + 3, clientRect.bottom - 8);

                SelectObject(memoryContext, oldActiveBrush);
                DeleteObject(activeBrush);
            }
        }

        BitBlt(deviceContext, 0, 0, clientRect.right, clientRect.bottom, memoryContext, 0, 0, SRCCOPY);

        SelectObject(memoryContext, oldBitmap);
        DeleteObject(memoryBitmap);
        DeleteDC(memoryContext);

        EndPaint(hwnd, &paint);
        return 0;
    }

    case WM_DESTROY:
        KillTimer(hwnd, 1);
        KillTimer(hwnd, 2);
        KillTimer(hwnd, 3);
        ClosePreview();
        return 0;
    }

    return DefWindowProcW(hwnd, message, wParam, lParam);
}

static LRESULT CALLBACK HotzoneProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_MOUSEMOVE) {
        RevealDock();
        return 0;
    }

    return DefWindowProcW(hwnd, message, wParam, lParam);
}

static void RestoreTaskbar() {
    if (g_taskbar && IsWindow(g_taskbar) && g_taskbarWasVisible) {
        ShowWindow(g_taskbar, SW_SHOW);
    }
}

static LONG WINAPI CrashHandler(EXCEPTION_POINTERS*) {
    RestoreTaskbar();
    return EXCEPTION_EXECUTE_HANDLER;
}

static BOOL WINAPI ConsoleHandler(DWORD controlType) {
    RestoreTaskbar();
    return FALSE;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int) {
    g_hInst = instance;

    wchar_t executablePath[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, executablePath, ARRAYSIZE(executablePath));

    std::wstring executableDirectory = executablePath;
    size_t lastSlash = executableDirectory.find_last_of(L"\\/");
    g_configDir = lastSlash == std::wstring::npos ? L"." : executableDirectory.substr(0, lastSlash);

    SetUnhandledExceptionFilter(CrashHandler);
    SetConsoleCtrlHandler(ConsoleHandler, TRUE);

    g_taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);

    if (g_taskbar) {
        g_taskbarWasVisible = IsWindowVisible(g_taskbar) != FALSE;

        if (g_taskbarWasVisible) {
            ShowWindow(g_taskbar, SW_HIDE);
        }
    }

    WNDCLASSW dockWindowClass = {};
    dockWindowClass.lpfnWndProc = DockProc;
    dockWindowClass.hInstance = instance;
    dockWindowClass.lpszClassName = DOCK_CLASS;
    dockWindowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&dockWindowClass);

    WNDCLASSW hotzoneWindowClass = {};
    hotzoneWindowClass.lpfnWndProc = HotzoneProc;
    hotzoneWindowClass.hInstance = instance;
    hotzoneWindowClass.lpszClassName = HOTZONE_CLASS;
    hotzoneWindowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&hotzoneWindowClass);

    WNDCLASSW previewWindowClass = {};
    previewWindowClass.lpfnWndProc = PreviewProc;
    previewWindowClass.hInstance = instance;
    previewWindowClass.lpszClassName = PREVIEW_CLASS;
    previewWindowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    previewWindowClass.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassW(&previewWindowClass);

    RECT workArea = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);

    g_hotzone = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE,
        HOTZONE_CLASS,
        L"",
        WS_POPUP,
        (int)workArea.left,
        (int)workArea.bottom - HOTZONE_HEIGHT,
        (int)workArea.right - (int)workArea.left,
        HOTZONE_HEIGHT,
        nullptr, nullptr, instance, nullptr);

    if (g_hotzone) {
        SetLayeredWindowAttributes(g_hotzone, 0, 1, LWA_ALPHA);
        SetWindowPos(g_hotzone, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOACTIVATE);
    }

    g_dock = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE,
        DOCK_CLASS,
        L"WinDock",
        WS_POPUP,
        0, 0, 1, 1,
        nullptr, nullptr, instance, nullptr);

    if (g_dock) {
        SetLayeredWindowAttributes(g_dock, RGB(255, 0, 255), 0, LWA_COLORKEY);
    }

    RebuildItems();
    UpdateLayout();

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    RestoreTaskbar();
    return 0;
}
