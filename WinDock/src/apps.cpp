#include "common.hpp"

namespace windock {

static std::unordered_map<std::wstring, std::shared_ptr<Gdiplus::Bitmap>> g_iconCache;

static std::shared_ptr<Gdiplus::Bitmap> GetIconBitmap(const std::wstring& exePath, HWND hwnd) {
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
    if (!icon && !exePath.empty()) {
        HICON largeIcon = nullptr;
        HICON smallIcon = nullptr;

        if (ExtractIconExW(exePath.c_str(), 0, &largeIcon, &smallIcon, 1) > 0) {
            icon = largeIcon ? largeIcon : smallIcon;
        }
    }

    if (!icon) return nullptr;

    Gdiplus::Bitmap* bitmap = Gdiplus::Bitmap::FromHICON(icon);
    if (!bitmap) return nullptr;

    return std::shared_ptr<Gdiplus::Bitmap>(bitmap);
}

void RefreshApps() {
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

    std::vector<AppItem> nextItems;
    LoadPinned(nextItems);

    for (auto& entry : running) {
        const std::wstring& exeKey = entry.first;
        std::vector<HWND>& windows = entry.second;

        AppItem* existing = nullptr;

        for (auto& item : nextItems) {
            if (item.exeKey == exeKey) {
                existing = &item;
                break;
            }
        }

        if (!existing) {
            AppItem item;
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
            item.bitmap = cached->second;
        }

        if (!item.bitmap) {
            HWND sourceWindow = item.windows.empty() ? nullptr : item.windows.front();
            item.bitmap = GetIconBitmap(item.exePath, sourceWindow);

            if (item.bitmap) {
                g_iconCache[item.exeKey] = item.bitmap;
            }
        }
    }

    std::stable_sort(nextItems.begin(), nextItems.end(),
        [](const AppItem& left, const AppItem& right) {
            if (left.pinned != right.pinned) return left.pinned;
            return _wcsicmp(left.name.c_str(), right.name.c_str()) < 0;
        });

    g_items = std::move(nextItems);
}

}
