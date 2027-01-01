#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

static const char* const UserAgent = "LunaUpdater/2.0";
static const size_t MaxDownload = 256 * 1024 * 1024;

std::string Download(const std::string& url, uint64_t expectedSize, const std::function<bool(uint64_t)>& progress);
