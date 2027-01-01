#pragma once

#include <filesystem>
#include <vector>

std::filesystem::path StagingDirectory(const std::filesystem::path& root);

void RecoverInstall(const std::filesystem::path& root);
void InstallFiles(const std::filesystem::path& root, const std::vector<std::filesystem::path>& files);
void BackupConfig(const std::filesystem::path& userData);
