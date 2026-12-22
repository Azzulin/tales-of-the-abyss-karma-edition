#include "ra_account.h"

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <system_error>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dpapi.h>
#include <winhttp.h>

#include "rc_api_user.h"
#include "rc_error.h"
#include "rc_version.h"

namespace toa::ra
{
namespace
{
constexpr size_t kMostFile = 64u * 1024u, kMostBody = 16u * 1024u * 1024u;
constexpr wchar_t kNote[] = L"Tales of the Abyss Karma Edition: RetroAchievements";

std::wstring wide(const std::string &s)
{
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n > 0 ? n : 0), L'\0');
    if (n > 0)
        MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

struct Handle
{
    HINTERNET h = nullptr;
    ~Handle()
    {
        if (h)
            WinHttpCloseHandle(h);
    }
};
} // namespace

std::filesystem::path accountFile(const std::filesystem::path &folder) { return folder / "retroachievements.dat"; }

bool load(const std::filesystem::path &file, Account &account)
{
    std::ifstream in(file, std::ios::binary);
    std::string kept((std::istreambuf_iterator<char>(in)), {});
    if (kept.empty() || kept.size() > kMostFile)
        return false;
    DATA_BLOB from{static_cast<DWORD>(kept.size()), reinterpret_cast<BYTE *>(kept.data())}, to{};
    if (!CryptUnprotectData(&from, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &to))
        return false; // another Windows user or another PC: sign in there
    const std::string text(reinterpret_cast<const char *>(to.pbData), to.cbData);
    SecureZeroMemory(to.pbData, to.cbData);
    LocalFree(to.pbData);
    const size_t cut = text.find('\n');
    if (cut == std::string::npos || cut == 0u || cut + 1u >= text.size())
        return false;
    account = {text.substr(0u, cut), text.substr(cut + 1u)};
    return true;
}

bool save(const std::filesystem::path &file, const Account &account)
{
    std::string text = account.user + "\n" + account.token;
    DATA_BLOB from{static_cast<DWORD>(text.size()), reinterpret_cast<BYTE *>(text.data())}, to{};
    const bool done = CryptProtectData(&from, kNote, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &to);
    SecureZeroMemory(text.data(), text.size());
    if (!done)
        return false;
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char *>(to.pbData), static_cast<std::streamsize>(to.cbData));
    out.close();
    LocalFree(to.pbData);
    return static_cast<bool>(out);
}

void forget(const std::filesystem::path &file)
{
    std::error_code error;
    std::filesystem::remove(file, error);
}

std::string testHost()
{
    char *value = nullptr;
    size_t size = 0u;
    std::string host;
    if (_dupenv_s(&value, &size, "TOA_RA_HOST") == 0 && value)
        host = value;
    std::free(value);
    constexpr char kHere[] = "http://127.0.0.1:";
    return host.rfind(kHere, 0u) == 0u && host.find_first_not_of("0123456789", sizeof(kHere) - 1u) == std::string::npos ? host : std::string();
}

std::string userAgent() { return std::string("TalesOfTheAbyssKarmaEdition/" TOA_VERSION " (Windows) rcheevos/") + RCHEEVOS_VERSION_STRING; }

Answer request(const std::string &url, const std::string &body, const std::string &contentType)
{
    Answer answer;
    const std::wstring address = wide(url);
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    wchar_t host[256]{};
    parts.lpszHostName = host, parts.dwHostNameLength = 256u;
    parts.dwUrlPathLength = static_cast<DWORD>(-1), parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(address.c_str(), 0u, 0u, &parts))
        return answer;
    const bool secure = parts.nScheme == INTERNET_SCHEME_HTTPS;
    if (!secure && std::wstring(host) != L"127.0.0.1") // the token never goes out in the open
        return answer;
    Handle session{WinHttpOpen(wide(userAgent()).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0u)};
    if (!session.h)
        return answer;
    WinHttpSetTimeouts(session.h, 10000, 10000, 15000, 20000);
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    WinHttpSetOption(session.h, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));
    Handle connection{WinHttpConnect(session.h, host, parts.nPort, 0u)};
    if (!connection.h)
        return answer;
    const std::wstring path = std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) + std::wstring(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    Handle call{WinHttpOpenRequest(connection.h, body.empty() ? L"GET" : L"POST", path.empty() ? L"/" : path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                   WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0u)};
    if (!call.h)
        return answer;
    const std::wstring header = L"Content-Type: " + wide(contentType.empty() ? "application/x-www-form-urlencoded" : contentType);
    const DWORD length = static_cast<DWORD>(body.size());
    if (!WinHttpSendRequest(call.h, body.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : header.c_str(), body.empty() ? 0u : static_cast<DWORD>(-1),
                            body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char *>(body.data()), length, length, 0u) ||
        !WinHttpReceiveResponse(call.h, nullptr))
        return answer;
    DWORD status = 0u, size = sizeof(status);
    WinHttpQueryHeaders(call.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    char buffer[16384];
    for (DWORD got = 0u;;)
    {
        if (!WinHttpReadData(call.h, buffer, sizeof(buffer), &got) || answer.body.size() + got > kMostBody)
            return {};
        if (got == 0u)
            break;
        answer.body.append(buffer, got);
    }
    answer.status = static_cast<int>(status);
    return answer;
}

bool signIn(const std::string &user, std::string password, Account &account, std::string &error)
{
    rc_api_login_request_t ask{};
    ask.username = user.c_str(), ask.password = password.c_str();
    const std::string test = testHost();
    rc_api_host_t host{};
    host.host = test.empty() ? nullptr : test.c_str();
    rc_api_request_t made{};
    const int ready = test.empty() ? rc_api_init_login_request(&made, &ask) : rc_api_init_login_request_hosted(&made, &ask, &host);
    SecureZeroMemory(password.data(), password.size());
    if (ready != RC_OK)
    {
        error = "The name or the password is missing.";
        return false;
    }
    std::string body = made.post_data ? made.post_data : "";
    const Answer answer = request(made.url, body, made.content_type ? made.content_type : "");
    SecureZeroMemory(body.data(), body.size());
    rc_api_destroy_request(&made);
    if (answer.status == 0)
    {
        error = "RetroAchievements did not answer. Check the internet connection and try again.";
        return false;
    }
    rc_api_server_response_t got{};
    got.body = answer.body.c_str(), got.body_length = answer.body.size(), got.http_status_code = answer.status;
    rc_api_login_response_t login{};
    const int result = rc_api_process_login_server_response(&login, &got);
    const bool fine = result == RC_OK && login.response.succeeded && login.username && login.api_token;
    if (fine)
        account = {login.username, login.api_token};
    else
        error = login.response.error_message ? login.response.error_message : "RetroAchievements did not accept the sign-in (" + std::to_string(answer.status) + ").";
    rc_api_destroy_login_response(&login);
    return fine;
}
} // namespace toa::ra
