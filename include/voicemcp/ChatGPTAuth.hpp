#pragma once
#include <string>
#include <vector>
namespace voicemcp {
// The OS layer generates cryptographic state, nonce and S256 challenge,
// binds the loopback listener, verifies OIDC and stores credentials in Keychain.
struct AuthorizationAttempt {
    std::string hostId, clientId, redirectUri, state, nonce, challenge;
};
std::string chatGPTAuthorizationURL(const AuthorizationAttempt&);
struct AuthorizationCode { std::string code, clientId; };
AuthorizationCode validateCallback(const AuthorizationAttempt&, const std::string& requestTarget);
std::string codeExchangeForm(const AuthorizationAttempt&, const AuthorizationCode&,
                             const std::string& verifier);
std::string refreshForm(const std::string& clientId, const std::string& refreshToken);
bool hasPlanScope(const std::string& grantedScopes);

}
