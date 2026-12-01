#include "common.hpp"

namespace windock {

enum MenuCommand {
    CMD_ACTIVATE = 1,
    CMD_MINIMIZE,
    CMD_MAXIMIZE,
    CMD_CLOSE_WINDOW,
    CMD_KILL_PROCESS,
    CMD_CLOSE_ALL,
    CMD_OPEN,
    CMD_TOGGLE_PIN
};

static void KillProcess(HWND window) {
    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);
    if (!processId) return;

    HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, processId);
    if (!process) return;

    TerminateProcess(process, 1);
    CloseHandle(process);
}

void ShowContextMenu(AppItem& item, POINT screenPoint) {
    HMENU contextMenu = CreatePopupMenu();

    if (!item.windows.empty()) {
        AppendMenuW(contextMenu, MF_STRING, CMD_ACTIVATE, L"Activer");
        AppendMenuW(contextMenu, MF_STRING, CMD_MINIMIZE, L"Minimiser");
        AppendMenuW(contextMenu, MF_STRING, CMD_MAXIMIZE, L"Maximiser / restaurer");
        AppendMenuW(contextMenu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(contextMenu, MF_STRING, CMD_CLOSE_WINDOW, L"Fermer la fenetre");
        AppendMenuW(contextMenu, MF_STRING, CMD_KILL_PROCESS, L"Forcer a fermer (kill)");
        AppendMenuW(contextMenu, MF_STRING, CMD_CLOSE_ALL, L"Fermer toutes les fenetres");
    }

    if (!item.exePath.empty()) {
        AppendMenuW(contextMenu, MF_STRING, CMD_OPEN, L"Ouvrir une nouvelle instance");
    }

    AppendMenuW(contextMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(contextMenu, MF_STRING, CMD_TOGGLE_PIN, item.pinned ? L"Retirer du dock" : L"Epingler au dock");

    SetForegroundWindow(g_dock);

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

    switch (selectedCommand) {
    case CMD_ACTIVATE:
        if (!item.windows.empty()) {
            ShowWindow(item.windows.front(), SW_RESTORE);
            SetForegroundWindow(item.windows.front());
        }
        break;

    case CMD_MINIMIZE:
        if (!item.windows.empty()) {
            ShowWindow(item.windows.front(), SW_MINIMIZE);
        }
        break;

    case CMD_MAXIMIZE:
        if (!item.windows.empty()) {
            HWND window = item.windows.front();

            if (IsZoomed(window)) {
                ShowWindow(window, SW_RESTORE);
            } else {
                ShowWindow(window, SW_MAXIMIZE);
            }
        }
        break;

    case CMD_CLOSE_WINDOW:
        if (!item.windows.empty()) {
            PostMessageW(item.windows.front(), WM_CLOSE, 0, 0);
        }
        break;

    case CMD_KILL_PROCESS:
        if (!item.windows.empty()) {
            KillProcess(item.windows.front());
        }
        break;

    case CMD_CLOSE_ALL:
        for (HWND window : item.windows) {
            PostMessageW(window, WM_CLOSE, 0, 0);
        }
        break;

    case CMD_OPEN:
        if (!item.exePath.empty()) {
            ShellExecuteW(nullptr, L"open", item.exePath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
        break;

    case CMD_TOGGLE_PIN:
        item.pinned = !item.pinned;
        SavePinned(g_items);
        RefreshApps();
        UpdateDockLayout();
        break;
    }
}

}
