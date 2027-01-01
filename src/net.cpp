#include "net.h"

#include <windows.h>
#include <winhttp.h>

#include <cstring>
#include <memory>
#include <stdexcept>

#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 0x00000800
#endif
#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
#define WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3 0x00002000
#endif

struct HandleCloser
{
    void operator()(HINTERNET handle) const { WinHttpCloseHandle(handle); }
};
using Handle = std::unique_ptr<void, HandleCloser>;

static void Check(bool ok)
{
    if (!ok)
        throw std::runtime_error("Could not download from GitHub (error " + std::to_string(GetLastError()) + "). Check your internet connection.");
}

std::string Download(const std::string& url, uint64_t expectedSize, const std::function<bool(uint64_t)>& progress)
{
    std::wstring wideUrl(url.begin(), url.end());
    wchar_t host[256];
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.lpszHostName = host;
    parts.dwHostNameLength = ARRAYSIZE(host);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    Check(WinHttpCrackUrl(wideUrl.c_str(), 0, 0, &parts));
    if (parts.nScheme != INTERNET_SCHEME_HTTPS)
        throw std::runtime_error("The download address is not secure.");
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength + parts.dwExtraInfoLength);

    const std::wstring agent(UserAgent, UserAgent + std::strlen(UserAgent));
    Handle session(WinHttpOpen(agent.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    Check(session != nullptr);
    DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
    if (!WinHttpSetOption(session.get(), WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols)))
    {
        protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
        WinHttpSetOption(session.get(), WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));
    }

    Handle connection(WinHttpConnect(session.get(), host, parts.nPort, 0));
    Check(connection != nullptr);
    Handle request(WinHttpOpenRequest(connection.get(), L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    Check(request != nullptr);
    Check(WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0));
    Check(WinHttpReceiveResponse(request.get(), nullptr));

    DWORD status = 0;
    DWORD length = sizeof(status);
    Check(WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &length, WINHTTP_NO_HEADER_INDEX));
    if (status != HTTP_STATUS_OK)
        throw std::runtime_error("GitHub answered with status " + std::to_string(status) + ". Try again later.");

    std::string data;
    for (;;)
    {
        char buffer[65536];
        DWORD read = 0;
        Check(WinHttpReadData(request.get(), buffer, sizeof(buffer), &read));
        if (read == 0)
            break;
        data.append(buffer, read);
        if (data.size() > MaxDownload)
            throw std::runtime_error("The download is larger than expected.");
        if (progress && !progress(data.size()))
            return {};
    }
    if (expectedSize != 0 && data.size() != expectedSize)
        throw std::runtime_error("The download is incomplete.");
    return data;
}
