#include "common.hpp"

namespace windock {

struct PreviewThumb {
    HWND source = nullptr;
    HTHUMBNAIL handle = nullptr;
    RECT dest{};
};

static std::vector<PreviewThumb> g_thumbs;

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

    case WM_DESTROY:
        for (auto& thumbnail : g_thumbs) {
            if (thumbnail.handle) {
                DwmUnregisterThumbnail(thumbnail.handle);
            }
        }

        g_thumbs.clear();
        g_preview = nullptr;
        return 0;
    }

    return DefWindowProcW(hwnd, message, wParam, lParam);
}

void ShowPreview(AppItem& item) {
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

    WNDCLASSW previewWindowClass = {};
    previewWindowClass.lpfnWndProc = PreviewProc;
    previewWindowClass.hInstance = g_hInst;
    previewWindowClass.lpszClassName = L"WinDockPreview";
    previewWindowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    previewWindowClass.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassW(&previewWindowClass);

    g_preview = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"WinDockPreview",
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

void ClosePreview() {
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

}
