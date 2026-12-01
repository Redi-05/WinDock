#include "common.hpp"

namespace windock {

std::wstring ConfigPath(const wchar_t* fileName) {
    return g_configDir + L"\\" + fileName;
}

void LoadPinned(std::vector<AppItem>& output) {
    std::wifstream file(ConfigPath(L"pinned.txt"));
    if (!file) return;

    std::wstring line;

    while (std::getline(file, line)) {
        if (line.empty() || line[0] == L'#' || line[0] == L';') continue;
        if (line.size() < 3) continue;

        AppItem item;
        item.exePath = line;
        item.exeKey = ToLower(line);
        item.name = FileNameOf(line);
        item.pinned = true;

        output.push_back(item);
    }
}

void SavePinned(const std::vector<AppItem>& items) {
    std::vector<std::wstring> pinnedPaths;

    for (const AppItem& item : items) {
        if (item.pinned && !item.exePath.empty()) {
            pinnedPaths.push_back(item.exePath);
        }
    }

    std::wofstream file(ConfigPath(L"pinned.txt"), std::ios::trunc);

    for (const std::wstring& path : pinnedPaths) {
        file << path << L"\n";
    }
}

}
