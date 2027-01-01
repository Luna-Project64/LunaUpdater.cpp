#include "release.h"

#include <nlohmann/json.hpp>

#include <cctype>
#include <stdexcept>

using Json = nlohmann::json;

std::optional<Version> ParseVersion(const std::string& text)
{
    // The previews of the Linux version are tagged as tp<number>, any real version is newer
    if (text.compare(0, 2, "tp") == 0)
    {
        const std::string number = text.substr(2);
        if (number.empty() || number.size() > 6 || number.find_first_not_of("0123456789") != std::string::npos)
            return std::nullopt;
        return Version{ 0, 0, 0, std::stoi(number) };
    }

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

static bool EndsWith(const std::string& text, const std::string& suffix)
{
    return text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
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
        if (!asset.is_object() || !EndsWith(GetString(asset, "name"), ".zip"))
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
