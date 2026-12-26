#pragma once
#include <string>
namespace voicemcp {
// The OS layer generates cryptographic state, nonce and S256 challenge,
// binds the loopback listener, verifies OIDC and stores credentials in Keychain.
struct AuthorizationAttempt {
    std::string hostId, clientId, redirectUri, state, nonce, challenge;
};
std::string chatGPTAuthorizationURL(const AuthorizationAttempt&);
}
