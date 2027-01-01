#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>

using Version = std::array<int, 4>;

std::optional<Version> ParseVersion(const std::string& text);

struct Release
{
    std::string tag;
    std::string notes;
    std::string url;
    std::string sha256;
    uint64_t size = 0;
};

Release ParseRelease(const std::string& json);
