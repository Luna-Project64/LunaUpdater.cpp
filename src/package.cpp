#include "package.h"
#include "names.h"

#include <miniz.h>

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <memory>
#include <stdexcept>

namespace fs = std::filesystem;

static std::wstring Lower(std::wstring text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return text;
}

static fs::path SafePath(const std::string& name)
{
    fs::path path = fs::u8path(name).lexically_normal();
    if (path.empty() || path.has_root_path() || name.find(':') != std::string::npos || *path.begin() == ".."
#ifdef DOWS
        || name.find('\\') != std::string::npos
#endif
        )
        throw std::runtime_error("The package contains an unsafe path: " + name);
    return path;
}

static bool IsUserData(const fs::path& path)
{
    std::wstring top = Lower(path.begin()->wstring());
    return top == L"config_user" || top == L"save";
}

static int InstallOrder(const fs::path& path)
{
    std::wstring name = Lower(path.wstring());
    return name == Lower(fs::path(UpdaterExecutable).wstring()) ? 2 : name == Lower(fs::path(LunaExecutable).wstring()) ? 1 : 0;
}

std::vector<fs::path> ExtractPackage(const std::string& zip, const fs::path& directory)
{
    mz_zip_archive archive{};
    if (!mz_zip_reader_init_mem(&archive, zip.data(), zip.size(), 0))
        throw std::runtime_error("The downloaded package is damaged.");
    std::unique_ptr<mz_zip_archive, mz_bool (*)(mz_zip_archive*)> closer(&archive, mz_zip_reader_end);

    std::vector<fs::path> files;
    for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&archive); i++)
    {
        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&archive, i, &stat))
            throw std::runtime_error("The downloaded package is damaged.");
        fs::path path = SafePath(stat.m_filename);
        if (stat.m_is_directory || IsUserData(path))
            continue;

        size_t size = 0;
        std::unique_ptr<void, void (*)(void*)> data(mz_zip_reader_extract_to_heap(&archive, i, &size, 0), mz_free);
        if (!data && stat.m_uncomp_size != 0)
            throw std::runtime_error("The downloaded package is damaged.");

        fs::create_directories((directory / path).parent_path());
        std::ofstream file(directory / path, std::ios::binary);
        if (size != 0)
            file.write(static_cast<const char*>(data.get()), static_cast<std::streamsize>(size));
        file.close();
        if (!file)
            throw std::runtime_error("Could not write " + path.u8string() + ". Is the disk full?");
#ifdef DOWS
        const auto mode = static_cast<fs::perms>(stat.m_external_attr >> 16) & fs::perms::all;
        const auto required = InstallOrder(path) != 0 ? static_cast<fs::perms>(0755) : static_cast<fs::perms>(0644);
        fs::permissions(directory / path, (mode & static_cast<fs::perms>(0755)) | required);
#endif
        files.push_back(path);
    }

    std::stable_sort(files.begin(), files.end(), [](const fs::path& a, const fs::path& b) { return InstallOrder(a) < InstallOrder(b); });
    if (std::none_of(files.begin(), files.end(), [](const fs::path& path) { return InstallOrder(path) == 1; }))
        throw std::runtime_error("The package does not contain " + std::string(LunaExecutable) + ".");
    return files;
}
