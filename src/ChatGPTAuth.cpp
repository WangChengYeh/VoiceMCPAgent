#include "voicemcp/ChatGPTAuth.hpp"
#include <stdexcept>
#include <string_view>
namespace voicemcp {
static std::string encode(std::string_view input) {
    constexpr char hex[] = "0123456789ABCDEF";
    std::string result;
    for (unsigned char c : input) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c=='-' || c=='_' || c=='.' || c=='~') result += c;
        else { result += '%'; result += hex[c>>4]; result += hex[c&15]; }
    }
    return result;
}
std::string chatGPTAuthorizationURL(const AuthorizationAttempt& a) {
    const bool initial = a.clientId.empty();
    const std::string prefix = "http://127.0.0.1:";
    const std::string suffix = "/auth/callback";
    if (a.hostId.empty() || a.state.empty() || a.nonce.empty() || a.challenge.empty() ||
        a.redirectUri.compare(0,prefix.size(),prefix) != 0 ||
        a.redirectUri.size() <= prefix.size()+suffix.size() ||
        a.redirectUri.substr(a.redirectUri.size()-suffix.size()) != suffix)
        throw std::invalid_argument("Invalid authorization attempt");
    const auto port = a.redirectUri.substr(prefix.size(),
        a.redirectUri.size()-prefix.size()-suffix.size());
    if (port.size()>5 || port.find_first_not_of("0123456789")!=std::string::npos ||
        std::stoi(port)<1 || std::stoi(port)>65535)
        throw std::invalid_argument("Invalid loopback port");
    std::string url = "https://auth.openai.com/api/accounts/authorize?";
    auto add = [&](const char* name, const std::string& value) {
        if (url.back()!='?') url += '&';
        url += name; url += '='; url += encode(value);
    };
    add("client_id",initial ? "dynamic_agent_client" : a.clientId);
    if (initial) add("agent_name_hint","VoiceMCPAgent");
    add("ext_agent_host_id",a.hostId);
    add("response_type","code");
    add("redirect_uri",a.redirectUri);
    add("scope","openid profile email offline_access resource.invoke chatgpt.tokens.use.direct");
    add("resource","https://api.openai.com/v1");
    add("state",a.state);
    add("nonce",a.nonce);
    add("code_challenge_method","S256");
    add("code_challenge",a.challenge);
    return url;
}
}
