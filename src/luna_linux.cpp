#include "luna.h"
#include "names.h"

#include <windows.h>
#include <shlobj.h>

#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/file.h>
#include <unistd.h>

#include <chrono>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

extern "C" void dows_thread_init();

fs::path InstallDirectory()
{
    return fs::read_symlink("/proc/self/exe").parent_path();
}

fs::path AppDataDirectory()
{
    char path[MAX_PATH];
    if (FAILED(SHGetFolderPathA(nullptr, CSIDL_APPDATA, nullptr, 0, path)))
        return {};
    return fs::path(path) / "Luna-Project64";
}

void InitThread()
{
    dows_thread_init();
}

bool LockInstance(const fs::path& root)
{
    // Kept open on purpose, the lock is released when the process exits
    int directory = open(root.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    return directory < 0 || flock(directory, LOCK_EX | LOCK_NB) == 0;
}

static std::vector<pid_t> FindLuna(const fs::path& root)
{
    std::vector<pid_t> pids;
    std::error_code error;
    const std::string executable = (fs::canonical(root, error) / LunaExecutable).string();
    for (fs::directory_iterator it("/proc", error), end; !error && it != end; it.increment(error))
    {
        std::error_code unreadable;
        const std::string running = fs::read_symlink(it->path() / "exe", unreadable).string();
        if (!unreadable && (running == executable || running == executable + " (deleted)"))
            pids.push_back(std::stoi(it->path().filename().string()));
    }
    return pids;
}

static bool HandlesTerminate(pid_t pid)
{
    std::ifstream status("/proc/" + std::to_string(pid) + "/status");
    const std::string field = "SigCgt:";
    for (std::string line; std::getline(status, line);)
    {
        if (line.compare(0, field.size(), field) == 0)
            return std::stoull(line.substr(field.size()), nullptr, 16) >> (SIGTERM - 1) & 1;
    }
    return false;
}

bool CloseLuna(const fs::path& root, unsigned timeoutMs)
{
    // DOWS turns SIGTERM into WM_CLOSE. Without its handler the signal would kill Luna and lose progress
    for (pid_t pid : FindLuna(root))
    {
        if (HandlesTerminate(pid))
            kill(pid, SIGTERM);
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (!FindLuna(root).empty())
    {
        if (std::chrono::steady_clock::now() > deadline)
            return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return true;
}

bool IsElevatedByPrompt()
{
    return false;
}

bool StartLuna(const fs::path& root)
{
    const std::string executable = (root / LunaExecutable).string();
    char* arguments[] = { const_cast<char*>(executable.c_str()), nullptr };

    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attributes;
    posix_spawn_file_actions_init(&actions);
    posix_spawnattr_init(&attributes);
    posix_spawn_file_actions_addchdir_np(&actions, root.c_str());
    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSID);
    pid_t pid;
    bool started = posix_spawn(&pid, executable.c_str(), &actions, &attributes, arguments, environ) == 0;
    posix_spawnattr_destroy(&attributes);
    posix_spawn_file_actions_destroy(&actions);
    return started;
}
