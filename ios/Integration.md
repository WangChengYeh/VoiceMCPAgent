# iOS integration (initial SDK)

Add the CMake-built static library and `include/` plus `ios/Voice.h` to an
iOS app, or add the C++ and Objective-C++ sources directly to an Xcode target.
Compile Objective-C++ with ARC. Deployment target: iOS 16+.

Required Info.plist entries:

- NSMicrophoneUsageDescription: Speak to your voice agent.
- NSSpeechRecognitionUsageDescription: Convert your voice into agent commands.
- NSLocalNetworkUsageDescription: Connect to a user-selected local MCP server.

For development, use HTTPS MCP endpoints or a specifically scoped ATS exception;
do not disable ATS globally. No third-party AI API key should be shipped in an app.

Push-to-talk: invoke VMVoice.startWithLocale, then finish when button released.
Pass final transcripts to Agent::turn on a dedicated worker queue. Re-enter the
main queue before invoking VMVoice.speak. Cancel while leaving the screen.
Default to on-device recognition; ask before allowing network recognition.

The full iOS OAuth loopback lifecycle (secure random, callback listener,
state/nonce/PKCE verification, OIDC signature verification, scope checking,
Keychain refresh/sign-out and multiple profiles) and Responses API model
adapter have not yet been implemented. Do not mark a user as signed-in based
on a URL callback alone. The official OSS flow requires the same registered
loopback URI during authorization and exchange; native iOS feasibility needs
a real-device test. Never substitute a private consumer endpoint or a CLI's
borrowed client ID.

## Cloud Session architecture

The preferred architecture now uses an existing provider-hosted session, not
a local Agent model adapter. CloudSession is an in-memory reference mailbox;
after a role-authenticated HTTPS MCP relay exists, map the phone's final
transcript to voice_submit, poll for the correlated reply and acknowledge it.
Do not route to Agent::turn automatically. No separately billed API or BYOK
mode is allowed. Real provider continuation, network relay, iOS UI and
device testing remain pending. See the Chinese README for capability limits.
