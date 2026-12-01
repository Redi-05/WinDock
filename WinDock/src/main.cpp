#include "common.hpp"

using namespace Gdiplus;

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR commandLine, int) {
    int argumentCount = 0;
    LPWSTR* arguments = CommandLineToArgvW(commandLine, &argumentCount);

    if (arguments && argumentCount >= 2 && wcscmp(arguments[1], L"--guard") == 0) {
        int result = RunGuard(argumentCount, arguments);
        LocalFree(arguments);
        return result;
    }

    if (arguments) {
        LocalFree(arguments);
    }

    g_hInst = instance;

    wchar_t executablePath[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, executablePath, ARRAYSIZE(executablePath));

    std::wstring executableDirectory = executablePath;
    size_t lastSlash = executableDirectory.find_last_of(L"\\/");
    g_configDir = lastSlash == std::wstring::npos ? L"." : executableDirectory.substr(0, lastSlash);

    GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken = 0;
    GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr);

    SetUnhandledExceptionFilter(CrashHandler);
    SetConsoleCtrlHandler(ConsoleHandler, TRUE);

    HideTaskbar();
    CreateDockWindows();

    RefreshApps();
    UpdateDockLayout();

    MSG message;

    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    RestoreTaskbar();
    GdiplusShutdown(gdiplusToken);

    return 0;
}


namespace windock {

static int RunGuard(int argumentCount, LPWSTR* arguments) {
    if (argumentCount < 7) return 0;

    DWORD processId = (DWORD)wcstoul(arguments[2], nullptr, 10);

    RECT originalWorkArea = {
        (LONG)_wtoi(arguments[3]),
        (LONG)_wtoi(arguments[4]),
        (LONG)_wtoi(arguments[5]),
        (LONG)_wtoi(arguments[6])
    };

    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, processId);

    if (process) {
        WaitForSingleObject(process, INFINITE);
        CloseHandle(process);
    }

    HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);

    if (taskbar && !IsWindowVisible(taskbar)) {
        ShowWindow(taskbar, SW_SHOW);
    }

    SystemParametersInfoW(SPI_SETWORKAREA, 0, &originalWorkArea,
                          SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);

    return 0;
}

static LONG WINAPI CrashHandler(EXCEPTION_POINTERS*) {
    RestoreTaskbar();
    return EXCEPTION_EXECUTE_HANDLER;
}

static BOOL WINAPI ConsoleHandler(DWORD) {
    RestoreTaskbar();
    return FALSE;
}

}
