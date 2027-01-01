#pragma once

#ifdef DOWS
static const char* const LunaExecutable = "Project64";
static const char* const UpdaterExecutable = "LunaU";
static const char* const LatestRelease = "https://api.github.com/repos/Luna-Project64/Luna-Project64_Linux/releases/latest";
#else
static const char* const LunaExecutable = "Project64.exe";
static const char* const UpdaterExecutable = "LunaU.exe";
static const char* const LatestRelease = "https://api.github.com/repos/Luna-Project64/Luna-Project64/releases/latest";
#endif
