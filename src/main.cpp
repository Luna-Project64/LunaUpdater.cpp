#include "install.h"
#include "luna.h"
#include "names.h"
#include "net.h"
#include "package.h"
#include "release.h"
#include "sha256.h"
#include "../res/resource.h"

#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>
#ifdef DOWS
#include <dows.h>
#endif

#include <atomic>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

static const wchar_t* const Title = L"Luna Updater";
#ifdef DOWS
static const wchar_t* const Question = L"\nClose Luna's Project64 before you continue. Do you want to update?";
#else
static const wchar_t* const Question = L"\nLuna's Project64 will be closed to install the update. Do you want to update?";
#endif
static const unsigned CloseTimeoutMs = 15000;

enum : UINT
{
    WM_PROGRESS = WM_APP,
    WM_INSTALLING,
    WM_CLOSE_LUNA_FAILED,
    WM_FINISHED,
};

enum class Result
{
    Updated,
    Cancelled,
    Failed,
};

struct App
{
    fs::path root;
    Release release;
    std::string currentVersion;
    HWND window = nullptr;
    std::thread worker;
    std::atomic<bool> cancelled = false;
    bool installing = false;
    std::string error;
};

static std::wstring Widen(const std::string& text)
{
    int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(length, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
    return wide;
}

static std::wstring WindowsNewlines(const std::wstring& text)
{
    std::wstring result;
    for (wchar_t c : text)
    {
        if (c == L'\r')
            continue;
        if (c == L'\n')
            result += L'\r';
        result += c;
    }
    return result;
}

static void SetStatus(const App& app, const std::wstring& text)
{
    SetDlgItemTextW(app.window, IDC_STATUS, text.c_str());
}

static Result Update(App& app)
{
    const Release& release = app.release;
    std::string package = Download(release.url, release.size, [&](uint64_t received)
    {
        int percent = release.size ? static_cast<int>(received * 100 / release.size) : 0;
        PostMessageW(app.window, WM_PROGRESS, percent, 0);
        return !app.cancelled;
    });
    if (app.cancelled)
        return Result::Cancelled;
    if (!release.sha256.empty() && Sha256(package) != release.sha256)
        throw std::runtime_error("The downloaded package is damaged.");

    const fs::path staging = StagingDirectory(app.root);
    std::error_code error;
    fs::remove_all(staging, error);
    if (!fs::create_directories(staging, error))
        throw std::runtime_error("Luna's Project64 is in a folder that you can not write to. Move it to another folder, for example your Desktop, and try again.");
    auto files = ExtractPackage(package, staging);

    // Cancel is disabled when this returns, but it could be pressed during the extraction
    SendMessageW(app.window, WM_INSTALLING, 0, 0);
    if (app.cancelled)
        return Result::Cancelled;
    while (!CloseLuna(app.root, CloseTimeoutMs))
    {
        if (SendMessageW(app.window, WM_CLOSE_LUNA_FAILED, 0, 0) != IDRETRY)
            return Result::Cancelled;
    }
    BackupConfig(AppDataDirectory());
    BackupConfig(app.root / "Config_User");
    InstallFiles(app.root, files);
    return Result::Updated;
}

static void RunUpdate(App& app)
{
    InitThread();
    Result result = Result::Failed;
    try
    {
        result = Update(app);
    }
    catch (const std::exception& error)
    {
        app.error = error.what();
    }
    if (result != Result::Updated)
    {
        std::error_code error;
        fs::remove_all(StagingDirectory(app.root), error);
    }
    PostMessageW(app.window, WM_FINISHED, static_cast<WPARAM>(result), 0);
}

static void Finish(App& app, Result result)
{
    app.worker.join();
    app.installing = false;
    if (result == Result::Failed)
    {
        MessageBoxW(app.window, (L"The update was not installed.\n\n" + Widen(app.error)).c_str(), Title, MB_OK | MB_ICONERROR);
    }
    else if (result == Result::Updated)
    {
        if (IsElevatedByPrompt())
            MessageBoxW(app.window, L"The update has been installed successfully!\n\nStart Luna's Project64 the way you normally do.", Title, MB_OK | MB_ICONINFORMATION);
        else if (!StartLuna(app.root))
            MessageBoxW(app.window, L"The update has been installed, but Luna's Project64 could not be started.", Title, MB_OK | MB_ICONWARNING);
    }
    EndDialog(app.window, 0);
}

static void InitDialog(App& app)
{
    std::wstring status = L"New version available: " + Widen(app.release.tag) + L".";
    if (!app.currentVersion.empty())
        status += L" Current version is " + Widen(app.currentVersion) + L".";
    SetStatus(app, status + Question);
    SetDlgItemTextW(app.window, IDC_NOTES, WindowsNewlines(Widen(app.release.notes)).c_str());
    ShowWindow(GetDlgItem(app.window, IDC_PROGRESS), SW_HIDE);
    SetForegroundWindow(app.window);
}

static INT_PTR CALLBACK DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_INITDIALOG)
    {
        SetWindowLongPtrW(window, DWLP_USER, lParam);
        App& app = *reinterpret_cast<App*>(lParam);
        app.window = window;
        InitDialog(app);
        SetFocus(GetDlgItem(window, IDC_UPDATE));
        return FALSE;
    }

    App* app = reinterpret_cast<App*>(GetWindowLongPtrW(window, DWLP_USER));
    if (!app)
        return FALSE;

    switch (message)
    {
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_UPDATE && !app->worker.joinable())
        {
            EnableWindow(GetDlgItem(window, IDC_UPDATE), FALSE);
            SetDlgItemTextW(window, IDCANCEL, L"Cancel");
            ShowWindow(GetDlgItem(window, IDC_PROGRESS), SW_SHOW);
            SetStatus(*app, L"Downloading " + Widen(app->release.tag) + L"...");
            app->worker = std::thread(RunUpdate, std::ref(*app));
        }
        else if (LOWORD(wParam) == IDCANCEL && !app->installing)
        {
            app->cancelled = true;
            if (!app->worker.joinable())
                EndDialog(window, 0);
        }
        return TRUE;
    case WM_PROGRESS:
        SendDlgItemMessageW(window, IDC_PROGRESS, PBM_SETPOS, wParam, 0);
        return TRUE;
    case WM_INSTALLING:
        app->installing = true;
        EnableWindow(GetDlgItem(window, IDCANCEL), FALSE);
        SetStatus(*app, L"Installing " + Widen(app->release.tag) + L"...");
        return TRUE;
    case WM_CLOSE_LUNA_FAILED:
        SetWindowLongPtrW(window, DWLP_MSGRESULT, MessageBoxW(window, L"Luna's Project64 is still running. Save your progress and close it, then press Retry.", Title, MB_RETRYCANCEL | MB_ICONWARNING));
        return TRUE;
    case WM_FINISHED:
        Finish(*app, static_cast<Result>(wParam));
        return TRUE;
    }
    return FALSE;
}

static int Run(HINSTANCE instance, const std::vector<std::string>& arguments)
{
    INITCOMMONCONTROLSEX controls{ sizeof(controls), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&controls);

    try
    {
        App app;
        app.root = InstallDirectory();
        if (!LockInstance(app.root))
            return 0;
        for (const auto& argument : arguments)
        {
            if (ParseVersion(argument))
                app.currentVersion = argument;
        }
        RecoverInstall(app.root);
        app.release = ParseRelease(Download(LatestRelease, 0, nullptr));
        if (!app.currentVersion.empty() && ParseVersion(app.release.tag) <= ParseVersion(app.currentVersion))
            return 0;
        DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_UPDATER), nullptr, DialogProc, reinterpret_cast<LPARAM>(&app));
    }
    catch (const std::exception& error)
    {
        MessageBoxW(nullptr, Widen(error.what()).c_str(), Title, MB_OK | MB_ICONERROR);
        return 1;
    }
    return 0;
}

#ifdef DOWS
__attribute__((visibility("hidden"))) IMAGE_DOS_HEADER __ImageBase;

static int DowsMain(int argc, char** argv)
{
    int result = Run(reinterpret_cast<HINSTANCE>(&__ImageBase), { argv + 1, argv + argc });
    // DOWS threads are still running and can not be stopped cleanly
    _Exit(result);
}

int main(int argc, char** argv)
{
    return dows_run_main(reinterpret_cast<HMODULE>(&__ImageBase), DowsMain, argc, argv);
}
#else
static std::string Narrow(const std::wstring& text)
{
    std::string narrow;
    for (wchar_t c : text)
        narrow += c < 128 ? static_cast<char>(c) : '?';
    return narrow;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, wchar_t*, int)
{
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)))
        return 1;

    int count = 0;
    wchar_t** wide = CommandLineToArgvW(GetCommandLineW(), &count);
    std::vector<std::string> arguments;
    for (int i = 1; wide && i < count; i++)
        arguments.push_back(Narrow(wide[i]));
    LocalFree(wide);
    return Run(instance, arguments);
}
#endif
