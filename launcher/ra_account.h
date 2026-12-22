#pragma once
#include <filesystem>
#include <string>

// The player's RetroAchievements account (docs/fork/retroachievements.md), for the launcher, which signs in, and the game, which only
// reads what is kept. Windows only. The password goes to RetroAchievements once and is not kept; the name and the token it
// answers with are, encrypted for this Windows user, in a file of their own: toa.ini and the logs are what people attach to reports.
namespace toa::ra
{
struct Account
{
    std::string user, token;
};
std::filesystem::path accountFile(const std::filesystem::path &folder);
bool load(const std::filesystem::path &file, Account &account);
bool save(const std::filesystem::path &file, const Account &account);
void forget(const std::filesystem::path &file);

// Empty: RetroAchievements' own. TOA_RA_HOST=http://127.0.0.1:PORT (tests): a server on this PC; any other place is refused.
std::string testHost();
std::string userAgent();

struct Answer
{
    int status = 0; // HTTP, 0: nobody answered
    std::string body;
};
// Blocks: for a thread of its own. No log: the address and the body hold the token.
Answer request(const std::string &url, const std::string &body, const std::string &contentType);

bool signIn(const std::string &user, std::string password, Account &account, std::string &error);
} // namespace toa::ra
