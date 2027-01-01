#pragma once

#include <filesystem>

std::filesystem::path InstallDirectory();
std::filesystem::path AppDataDirectory();

bool LockInstance(const std::filesystem::path& root);
bool CloseLuna(const std::filesystem::path& root, unsigned timeoutMs);
bool IsElevatedByPrompt();
bool StartLuna(const std::filesystem::path& root);
