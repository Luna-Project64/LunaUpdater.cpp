#pragma once

#include <filesystem>
#include <string>
#include <vector>

std::vector<std::filesystem::path> ExtractPackage(const std::string& zip, const std::filesystem::path& directory);
