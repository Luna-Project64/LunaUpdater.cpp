#include "luna.h"
#include "names.h"

#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>

#include <memory>
#include <vector>

namespace fs = std::filesystem;

struct HandleCloser
{
    void operator()(HANDLE handle) const { CloseHandle(handle); }
};
using Handle = std::unique_ptr<void, HandleCloser>;

fs::path InstallDirectory()
{
    std::vector<wchar_t> path(32768);
    GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    return fs::path(path.data()).parent_path();
}

fs::path AppDataDirectory()
{
    wchar_t path[MAX_PATH];
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, path)))
        return {};
    return fs::path(path) / "Luna-Project64";
}

void InitThread()
{
}

bool LockInstance(const fs::path&)
{
    // Kept open on purpose, the mutex is released when the process exits
    HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\LunaUpdater");
    return mutex && GetLastError() != ERROR_ALREADY_EXISTS;
}

static bool BelongsTo(DWORD pid, const fs::path& executable)
{
    Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
    std::vector<wchar_t> path(32768);
    DWORD length = static_cast<DWORD>(path.size());
    if (!process || !QueryFullProcessImageNameW(process.get(), 0, path.data(), &length))
        return GetLastError() == ERROR_ACCESS_DENIED;
    std::error_code error;
    return fs::equivalent(path.data(), executable, error);
}

static std::vector<DWORD> FindLuna(const fs::path& root)
{
    std::vector<DWORD> pids;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return pids;
    Handle closer(snapshot);
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry))
    {
        if (lstrcmpiW(entry.szExeFile, fs::path(LunaExecutable).c_str()) == 0 && BelongsTo(entry.th32ProcessID, root / LunaExecutable))
            pids.push_back(entry.th32ProcessID);
    }
    return pids;
}

static BOOL CALLBACK RequestClose(HWND window, LPARAM pid)
{
    DWORD owner = 0;
    GetWindowThreadProcessId(window, &owner);
    if (owner == static_cast<DWORD>(pid) && IsWindowVisible(window) && IsWindowEnabled(window) && !GetWindow(window, GW_OWNER))
        PostMessageW(window, WM_CLOSE, 0, 0);
    return TRUE;
}

bool CloseLuna(const fs::path& root, unsigned timeoutMs)
{
    for (DWORD pid : FindLuna(root))
        EnumWindows(RequestClose, static_cast<LPARAM>(pid));

    ULONGLONG start = GetTickCount64();
    while (!FindLuna(root).empty())
    {
        if (GetTickCount64() - start > timeoutMs)
            return false;
        Sleep(100);
    }
    return true;
}

bool IsElevatedByPrompt()
{
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return false;
    Handle closer(token);
    TOKEN_ELEVATION_TYPE type = TokenElevationTypeDefault;
    DWORD length = 0;
    return GetTokenInformation(token, TokenElevationType, &type, sizeof(type), &length) && type == TokenElevationTypeFull;
}

bool StartLuna(const fs::path& root)
{
    fs::path executable = root / LunaExecutable;
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", executable.c_str(), nullptr, root.c_str(), SW_SHOWNORMAL)) > 32;
}
