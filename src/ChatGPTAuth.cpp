#include "voicemcp/ChatGPTAuth.hpp"
#include <stdexcept>
#include <string_view>
#include <map>
#include <sstream>
#include <cctype>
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

static std::string decode(std::string_view input) {
    std::string out;
    auto hex=[](char c)->int {
        if(c>='0'&&c<='9') return c-'0';
        if(c>='A'&&c<='F') return c-'A'+10;
        if(c>='a'&&c<='f') return c-'a'+10;
        return -1;
    };
    for(size_t i=0;i<input.size();++i) {
        char c=input[i];
        if(c=='%') {
            if(i+2>=input.size()||hex(input[i+1])<0||hex(input[i+2])<0)
                throw std::invalid_argument("Malformed callback encoding");
            c=static_cast<char>(hex(input[i+1])*16+hex(input[i+2])); i+=2;
        } else if(c=='+') c=' ';
        if(static_cast<unsigned char>(c)<32 || c==127)
            throw std::invalid_argument("Invalid callback character");
        out+=c;
    }
    return out;
}
AuthorizationCode validateCallback(const AuthorizationAttempt& a,const std::string& target) {
    constexpr std::string_view prefix="/auth/callback?";
    if(target.size()>16384 || target.compare(0,prefix.size(),prefix)!=0 ||
       target.find('#')!=std::string::npos)
        throw std::invalid_argument("Invalid callback path");
    std::map<std::string,std::string> params;
    size_t from=prefix.size();
    while(from<target.size()) {
        size_t end=target.find('&',from);
        auto pair=std::string_view(target).substr(from,end==std::string::npos?end:end-from);
        size_t eq=pair.find('=');
        if(eq==std::string_view::npos || !params.emplace(decode(pair.substr(0,eq)),
            decode(pair.substr(eq+1))).second) throw std::invalid_argument("Invalid callback parameters");
        if(end==std::string::npos) break;
        from=end+1;
    }
    if(a.state.empty() || params["state"]!=a.state)
        throw std::invalid_argument("OAuth state mismatch");
    if(params.count("error")) throw std::runtime_error("Authorization not granted");
    auto client=params["client_id"];
    if(!a.clientId.empty()) {
        if(!client.empty() && client!=a.clientId) throw std::invalid_argument("Client ID mismatch");
        client=a.clientId;
    }
    if(client.empty() || client=="dynamic_agent_client" || params["code"].empty())
        throw std::invalid_argument("Incomplete authorization");
    return {params["code"],client};
}
static std::string form(std::initializer_list<std::pair<std::string,std::string>> values) {
    std::string out;
    for(const auto& p:values) {
        if(!out.empty()) out+='&';
        out+=encode(p.first)+"="+encode(p.second);
    }
    return out;
}
std::string codeExchangeForm(const AuthorizationAttempt& a,const AuthorizationCode& c,
                             const std::string& verifier) {
    if(c.clientId.empty()||c.clientId=="dynamic_agent_client"||c.code.empty()||
       verifier.size()<43||verifier.size()>128||(!a.clientId.empty()&&a.clientId!=c.clientId))
        throw std::invalid_argument("Invalid token exchange");
    (void)chatGPTAuthorizationURL(a);
    return form({{"grant_type","authorization_code"},{"client_id",c.clientId},{"code",c.code},
      {"code_verifier",verifier},{"redirect_uri",a.redirectUri},{"resource","https://api.openai.com/v1"}});
}
std::string refreshForm(const std::string& clientId,const std::string& token) {
    if(clientId.empty()||clientId=="dynamic_agent_client"||token.empty())
        throw std::invalid_argument("Invalid renewable session");
    return form({{"grant_type","refresh_token"},{"client_id",clientId},{"refresh_token",token},
        {"resource","https://api.openai.com/v1"}});
}
bool hasPlanScope(const std::string& scopes) {
    std::istringstream words(scopes); std::string word; bool use=false, invoke=false;
    while(words>>word) { use|=word=="chatgpt.tokens.use.direct"; invoke|=word=="resource.invoke"; }
    return use&&invoke;
}
}
