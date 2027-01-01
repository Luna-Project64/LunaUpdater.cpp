#include "release.h"
#include "names.h"

#include <nlohmann/json.hpp>

#include <cctype>
#include <stdexcept>

using Json = nlohmann::json;

std::optional<Version> ParseVersion(const std::string& text)
{
    Version version{};
    size_t pos = !text.empty() && (text[0] == 'v' || text[0] == 'V') ? 1 : 0;
    for (size_t part = 0; part < version.size(); part++)
    {
        size_t start = pos;
        while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos])))
        {
            if (pos - start >= 6)
                return std::nullopt;
            version[part] = version[part] * 10 + (text[pos++] - '0');
        }
        if (pos == start)
            return std::nullopt;
        if (pos == text.size() || text[pos] != '.')
            return part > 0 ? std::optional(version) : std::nullopt;
        pos++;
    }
    return version;
}

static std::string GetString(const Json& object, const char* name)
{
    auto it = object.find(name);
    return it != object.end() && it->is_string() ? it->get<std::string>() : "";
}

static bool IsPackage(const std::string& name)
{
#ifdef DOWS
    return name == PackageName;
#else
    const std::string extension = ".zip";
    return name.size() >= extension.size() && name.compare(name.size() - extension.size(), extension.size(), extension) == 0;
#endif
}

Release ParseRelease(const std::string& json)
{
    Json document = Json::parse(json, nullptr, false);
    if (!document.is_object())
        throw std::runtime_error("GitHub returned an unexpected answer.");

    Release release;
    release.tag = GetString(document, "tag_name");
    release.notes = GetString(document, "body");

    for (const auto& asset : document.value("assets", Json::array()))
    {
        if (!asset.is_object() || !IsPackage(GetString(asset, "name")))
            continue;

        release.url = GetString(asset, "browser_download_url");
        auto size = asset.find("size");
        if (size != asset.end() && size->is_number_unsigned())
            release.size = size->get<uint64_t>();
        const std::string prefix = "sha256:";
        std::string digest = GetString(asset, "digest");
        if (digest.compare(0, prefix.size(), prefix) == 0)
            release.sha256 = digest.substr(prefix.size());
        break;
    }

    if (!ParseVersion(release.tag) || release.url.empty())
        throw std::runtime_error("The latest release has no package to download.");
    return release;
}
