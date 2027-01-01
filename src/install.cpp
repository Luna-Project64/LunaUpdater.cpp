#include "install.h"
#include "names.h"

#include <chrono>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>

namespace fs = std::filesystem;

static const char* const Incomplete = "incomplete";

static fs::path BackupDirectory(const fs::path& root)
{
    return root / "LunaU.backup";
}

fs::path StagingDirectory(const fs::path& root)
{
    return root / "LunaU.staging";
}

static bool Move(const fs::path& from, const fs::path& to)
{
    std::error_code error;
    for (int attempt = 0; attempt < 30; attempt++)
    {
        fs::rename(from, to, error);
        if (!error)
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return false;
}

// On Windows the running updater can not be deleted after it was moved here, everything else has to go anyway.
static void RemoveBackup(const fs::path& root)
{
    std::error_code error;
    std::vector<fs::path> entries;
    for (fs::directory_iterator it(BackupDirectory(root), error), end; !error && it != end; it.increment(error))
        entries.push_back(it->path());
    for (const auto& entry : entries)
        fs::remove_all(entry, error);
    fs::remove(BackupDirectory(root), error);
}

void RecoverInstall(const fs::path& root)
{
    std::error_code error;
    const fs::path backup = BackupDirectory(root);
    bool restored = true;
    if (fs::exists(backup / Incomplete, error))
    {
        std::vector<fs::path> files;
        for (const auto& entry : fs::recursive_directory_iterator(backup))
        {
            if (entry.is_regular_file() && entry.path() != backup / Incomplete)
                files.push_back(entry.path().lexically_relative(backup));
        }
        for (const auto& file : files)
        {
            if (file == UpdaterExecutable && fs::exists(root / file, error))
                continue;
            restored = Move(backup / file, root / file) && restored;
        }
    }
    if (!restored)
        throw std::runtime_error("An earlier update was interrupted and could not be undone. Close Luna's Project64 and run " + std::string(UpdaterExecutable) + " again.");
    fs::remove(backup / Incomplete, error);
    RemoveBackup(root);
    fs::remove_all(StagingDirectory(root), error);
    fs::remove(root / (std::string(UpdaterExecutable) + ".tmp"), error);
}

void InstallFiles(const fs::path& root, const std::vector<fs::path>& files)
{
    struct Step
    {
        fs::path file;
        bool hadOriginal;
        bool installed;
    };

    const fs::path backup = BackupDirectory(root);
    const fs::path staging = StagingDirectory(root);
    std::vector<Step> steps;
    std::error_code error;

    fs::create_directories(backup);
    if (!std::ofstream(backup / Incomplete))
        throw std::runtime_error("Could not write to the Luna's Project64 folder.");

    std::string failed;
    for (const auto& file : files)
    {
        fs::create_directories((root / file).parent_path(), error);
        fs::create_directories((backup / file).parent_path(), error);

        Step step{ file, fs::exists(root / file, error), false };
        if (step.hadOriginal && !Move(root / file, backup / file))
        {
            failed = file.u8string();
            break;
        }
        step.installed = Move(staging / file, root / file);
        steps.push_back(step);
        if (!step.installed)
        {
            failed = file.u8string();
            break;
        }
    }

    if (failed.empty())
    {
        fs::remove(backup / Incomplete, error);
        RemoveBackup(root);
        fs::remove_all(staging, error);
        return;
    }

    bool restored = true;
    for (auto step = steps.rbegin(); step != steps.rend(); ++step)
    {
        if (step->installed)
            restored = Move(root / step->file, staging / step->file) && restored;
        if (step->hadOriginal)
            restored = Move(backup / step->file, root / step->file) && restored;
    }
    if (!restored)
        throw std::runtime_error("Could not replace " + failed + " and could not undo the update. Run " + UpdaterExecutable + " again to restore the previous version.");
    RemoveBackup(root);
    throw std::runtime_error("Could not replace " + failed + ". The previous version was kept.");
}

void BackupConfig(const fs::path& userData)
{
    std::error_code error;
    const fs::path config = userData / "Config" / "Project64.cfg";
    if (fs::file_size(config, error) == 0 || error)
        return;
    fs::path copy = config;
    copy += ".before-update";
    fs::copy_file(config, copy, fs::copy_options::overwrite_existing, error);
}
