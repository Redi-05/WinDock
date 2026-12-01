#include "common.hpp"
#undef min
#undef max
std::min<int>(a, b)
std::max<int>(a, b)
namespace windock {

static int IconSizeFor(int iconCenter, int mouseX) {
    if (mouseX < 0) return BASE_ICON;

    int distance = iconCenter - mouseX;
    if (distance < 0) distance = -distance;

    double sigma = 70.0;
    double influence = std::exp(-(distance * distance) / (2.0 * sigma * sigma));
    double scale = 1.0 + ((double)(MAX_ICON - BASE_ICON) / BASE_ICON) * influence;

    return (int)std::lround(BASE_ICON * scale);
}

static bool IsItemActive(const AppItem& item) {
    HWND foreground = GetForegroundWindow();

    for (HWND window : item.windows) {
        if (window == foreground) return true;
    }

    return false;
}

static void AddRoundRect(Gdiplus::GraphicsPath& path, float x, float y, float width, float height, float radius) {
    float diameter = radius * 2.0f;

    path.AddArc(x, y, diameter, diameter, 180.0f, 90.0f);
    path.AddArc(x + width - diameter, y, diameter, diameter, 270.0f, 90.0f);
    path.AddArc(x + width - diameter, y + height - diameter, diameter, diameter, 0.0f, 90.0f);
    path.AddArc(x, y + height - diameter, diameter, diameter, 90.0f, 90.0f);
    path.CloseFigure();
}

static void UpdateLayeredFromBitmap(HWND hwnd, Gdiplus::Bitmap* bitmap, int x, int y) {
    int width = (int)bitmap->GetWidth();
    int height = (int)bitmap->GetHeight();

    BITMAPINFO bitmapInfo = {};
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = width;
    bitmapInfo.bmiHeader.biHeight = -height;
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP deviceBitmap = CreateDIBSection(nullptr, &bitmapInfo, DIB_RGB_COLORS, &bits, nullptr, 0);

    if (!deviceBitmap || !bits) {
        if (deviceBitmap) DeleteObject(deviceBitmap);
        return;
    }

    Gdiplus::Rect lockRect(0, 0, width, height);
    Gdiplus::BitmapData bitmapData;

    if (bitmap->LockBits(&lockRect, Gdiplus::ImageLockModeRead, Gdiplus::PixelFormat32bppPARGB, &bitmapData) == Gdiplus::Ok) {
        memcpy(bits, bitmapData.Scan0, width * height * 4);
        bitmap->UnlockBits(&bitmapData);
    }

    HDC screenContext = GetDC(nullptr);
    HDC memoryContext = CreateCompatibleDC(screenContext);
    HGDIOBJ oldBitmap = SelectObject(memoryContext, deviceBitmap);

    BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    POINT destination = { x, y };
    SIZE size = { width, height };
    POINT source = { 0, 0 };

    UpdateLayeredWindow(hwnd, screenContext, &destination, &size, memoryContext, &source, 0, &blend, ULW_ALPHA);

    SelectObject(memoryContext, oldBitmap);
    DeleteObject(deviceBitmap);
    DeleteDC(memoryContext);
    ReleaseDC(nullptr, screenContext);
}

void UpdateDockLayout() {
    int itemCount = (int)g_items.size();
    int slotWidth = MAX_ICON + GAP;
    int dockWidth = PAD * 2 + itemCount * MAX_ICON + (itemCount - 1) * GAP;
    int dockHeight = DOCK_HEIGHT;

    RECT workArea = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);

    g_dockLeft = (int)workArea.left + (((int)workArea.right - (int)workArea.left) - dockWidth) / 2;
    g_dockTop = (int)workArea.bottom - dockHeight + g_slide;

    SetWindowPos(g_dock, nullptr, g_dockLeft, g_dockTop, dockWidth, dockHeight,
                 SWP_NOZORDER | SWP_NOACTIVATE);

    for (int index = 0; index < itemCount; ++index) {
        int slotStart = PAD + index * slotWidth;
        int iconCenter = slotStart + MAX_ICON / 2;
        int iconSize = IconSizeFor(iconCenter, g_mouseX);

        g_items[index].rect.left = iconCenter - iconSize / 2;
        g_items[index].rect.right = iconCenter + iconSize / 2;
        g_items[index].rect.top = (dockHeight - iconSize) / 2;
        g_items[index].rect.bottom = g_items[index].rect.top + iconSize;
    }

    RenderDock();
}

void RenderDock() {
    if (g_items.empty() || !g_dock) return;

    RECT clientRect;
    GetClientRect(g_dock, &clientRect);

    int width = clientRect.right;
    int height = clientRect.bottom;

    Gdiplus::Bitmap bitmap(width, height, Gdiplus::PixelFormat32bppARGB);
    Gdiplus::Graphics graphics(&bitmap);

    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    graphics.Clear(Gdiplus::Color(0, 0, 0, 0));

    Gdiplus::GraphicsPath backgroundPath;
    AddRoundRect(backgroundPath, 0.0f, 4.0f, (float)width, (float)height - 8.0f, 18.0f);

    Gdiplus::SolidBrush backgroundBrush(Gdiplus::Color(210, 24, 24, 28));
    graphics.FillPath(&backgroundBrush, &backgroundPath);

    HWND foregroundWindow = GetForegroundWindow();

    for (int index = 0; index < (int)g_items.size(); ++index) {
        AppItem& item = g_items[index];
        int iconSize = item.rect.right - item.rect.left;

        bool isOpen = !item.windows.empty();
        bool isActive = false;

        for (HWND window : item.windows) {
            if (window == foregroundWindow) {
                isActive = true;
                break;
            }
        }

        float alpha = 1.0f;
        if (!isOpen && item.pinned) alpha = 0.55f;

        if (item.bitmap) {
            Gdiplus::RectF destination(
                (float)item.rect.left,
                (float)item.rect.top,
                (float)iconSize,
                (float)iconSize);

            Gdiplus::RectF source(
                0.0f,
                0.0f,
                (float)item.bitmap->GetWidth(),
                (float)item.bitmap->GetHeight());

            Gdiplus::ImageAttributes attributes;

            Gdiplus::ColorMatrix colorMatrix = {{
                1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                0.0f, 0.0f, 0.0f, alpha, 0.0f,
                0.0f, 0.0f, 0.0f, 0.0f, 1.0f
            }};

            attributes.SetColorMatrix(&colorMatrix, Gdiplus::ColorMatrixFlagsDefault,
                                      Gdiplus::ColorAdjustTypeBitmap);

        graphics.DrawImage(
            item.bitmap.get(),
            (REAL)item.rect.left,
            (REAL)item.rect.top,
            (REAL)iconSize,
            (REAL)iconSize,
            0.0f,
            0.0f,
            (REAL)item.bitmap->GetWidth(),
            (REAL)item.bitmap->GetHeight(),
            Gdiplus::UnitPixel,
            &attributes);
        }

        if (isOpen) {
            int centerX = (item.rect.left + item.rect.right) / 2;
            Gdiplus::Color dotColor = isActive ? Gdiplus::Color(255, 120, 190, 255)
                                               : Gdiplus::Color(180, 235, 235, 240);

            Gdiplus::SolidBrush dotBrush(dotColor);
            graphics.FillEllipse(&dotBrush, centerX - 3.0f, height - 12.0f, 6.0f, 4.0f);
        }
    }

    UpdateLayeredFromBitmap(g_dock, &bitmap, g_dockLeft, g_dockTop);
}

int ItemAt(int x, int y) {
    for (int index = 0; index < (int)g_items.size(); ++index) {
        RECT itemRect = g_items[index].rect;
        InflateRect(&itemRect, 6, 10);

        POINT point = { x, y };
        if (PtInRect(&itemRect, point)) return index;
    }

    return -1;
}

void RevealDock() {
    if (g_dockVisible && g_slideTarget == 0) return;

    RefreshApps();
    UpdateDockLayout();

    g_dockVisible = true;
    g_slideTarget = 0;

    ShowWindow(g_dock, SW_SHOWNA);
    SetTimer(g_dock, ID_ANIM, 10, nullptr);
    SetTimer(g_dock, ID_MOUSE_CHECK, 50, nullptr);
}

void HideDock() {
    if (!g_dockVisible) return;

    ClosePreview();
    EndMenu();

    g_slideTarget = DOCK_HEIGHT + 8;
    SetTimer(g_dock, ID_ANIM, 10, nullptr);
}

static LRESULT CALLBACK DockProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        SetTimer(hwnd, ID_REFRESH, 1000, nullptr);
        SetTimer(hwnd, ID_GUARD, 1000, nullptr);
        return 0;

    case WM_TIMER:
        if (wParam == ID_REFRESH) {
            RefreshApps();
            UpdateDockLayout();
        } else if (wParam == ID_GUARD) {
            MonitorGuard();
        } else if (wParam == ID_ANIM) {
            int difference = g_slideTarget - g_slide;
            int step = difference / 4;

            if (step > 0 && step < 4) step = 4;
            if (step < 0 && step > -4) step = -4;

            g_slide += step;

            bool reached = (step > 0 && g_slide >= g_slideTarget) ||
                           (step < 0 && g_slide <= g_slideTarget);

            if (reached) {
                g_slide = g_slideTarget;
                KillTimer(hwnd, ID_ANIM);

                if (g_slideTarget != 0) {
                    g_dockVisible = false;
                    ShowWindow(hwnd, SW_HIDE);
                    KillTimer(hwnd, ID_MOUSE_CHECK);
                }
            }

            UpdateDockLayout();
        } else if (wParam == ID_MOUSE_CHECK) {
            POINT cursor;
            GetCursorPos(&cursor);

            RECT dockRect;
            GetWindowRect(g_dock, &dockRect);

            bool insideDock = PtInRect(&dockRect, cursor) != FALSE;
            bool insidePreview = false;

            if (g_preview) {
                RECT previewRect;
                GetWindowRect(g_preview, &previewRect);
                insidePreview = PtInRect(&previewRect, cursor) != FALSE;
            }

            if (!insideDock && !insidePreview) {
                HideDock();
            }
        }

        return 0;

    case WM_MOUSEMOVE: {
        int mouseX = GET_X_LPARAM(lParam);
        int mouseY = GET_Y_LPARAM(lParam);

        g_mouseX = mouseX;
        UpdateDockLayout();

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
        UpdateDockLayout();
        HideDock();
        return 0;

    case WM_LBUTTONUP: {
        int clickedItem = ItemAt(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        if (clickedItem < 0) return 0;

        AppItem& item = g_items[clickedItem];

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

        POINT screenPoint = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ClientToScreen(hwnd, &screenPoint);

        ShowContextMenu(g_items[clickedItem], screenPoint);
        return 0;
    }

    case WM_DESTROY:
        KillTimer(hwnd, ID_REFRESH);
        KillTimer(hwnd, ID_ANIM);
        KillTimer(hwnd, ID_MOUSE_CHECK);
        KillTimer(hwnd, ID_GUARD);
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

void CreateDockWindows() {
    WNDCLASSW dockWindowClass = {};
    dockWindowClass.lpfnWndProc = DockProc;
    dockWindowClass.hInstance = g_hInst;
    dockWindowClass.lpszClassName = L"WinDockDock";
    dockWindowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&dockWindowClass);

    WNDCLASSW hotzoneWindowClass = {};
    hotzoneWindowClass.lpfnWndProc = HotzoneProc;
    hotzoneWindowClass.hInstance = g_hInst;
    hotzoneWindowClass.lpszClassName = L"WinDockHotzone";
    hotzoneWindowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&hotzoneWindowClass);

    RECT workArea = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);

    g_hotzone = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE,
        L"WinDockHotzone",
        L"",
        WS_POPUP,
        (int)workArea.left,
        (int)workArea.bottom - HOTZONE_HEIGHT,
        (int)workArea.right - (int)workArea.left,
        HOTZONE_HEIGHT,
        nullptr, nullptr, g_hInst, nullptr);

    if (g_hotzone) {
        SetLayeredWindowAttributes(g_hotzone, 0, 1, LWA_ALPHA);
        SetWindowPos(g_hotzone, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOACTIVATE);
    }

    g_dock = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE,
        L"WinDockDock",
        L"WinDock",
        WS_POPUP,
        0, 0, 1, 1,
        nullptr, nullptr, g_hInst, nullptr);
}

}
