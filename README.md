# VoiceMCPAgent

A small C++17 voice agent SDK, iOS first. Its only purpose is to connect a
user's existing AI subscription, microphone/speaker, and MCP tools.

**Initial development snapshot — not a usable standalone iOS app yet.**

## Provider policy

| Provider | Direct personal subscription inference | Implementation |
|---|---|---|
| ChatGPT | Conditional official Sign in with ChatGPT plan usage | OAuth URL builder; exchange, validation and inference pending |
| Claude | Not documented for a native iOS third-party client | Capability metadata only |
| Gemini | Developer API billing is separate | Capability metadata only |
| Grok | No public subscription inference authorization found | Capability metadata only |

No API keys, unofficial web-session tokens, CLI impersonation, or automatic
paid fallback. The user must explicitly authorize subscription usage.
Identity-only sign-in is not evidence of inference entitlement.

## Scope

- C++ provider interface and bounded conversation/tool loop.
- C++ MCP initialization, paginated tool listing and explicit call approval.
- iOS Objective-C++ HTTPS Streamable HTTP wire implementation (finite POST
  JSON/SSE responses; long-lived SSE, reconnect, notifications and MCP OAuth
  are pending).
- Native iOS push-to-talk STT and TTS using system frameworks.
- ChatGPT documented authorization URL construction.
- No shell, editor, Git client, code runner, or bundled language runtime.

## Build and test

Host C++ compiler (no dependencies):

```sh
make test
```

On macOS with Xcode and CMake, to build an iOS device static library:

```sh
cmake -S . -B build/ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 -DBUILD_TESTING=OFF
cmake --build build/ios --config Release
```

See [iOS integration](ios/Integration.md).

## Official documentation

- [Sign in with ChatGPT](https://developers.openai.com/siwc/token-sharing-open-source)
- [Registration and sign-in](https://developers.openai.com/siwc/token-sharing-open-source/sign-in)
- [Preview limitations](https://developers.openai.com/siwc/token-sharing-open-source/preview-limitations)
- [Claude Platform linked billing](https://platform.claude.com/docs/en/manage-claude/oauth-apps/linked-billing)
- [Gemini API pricing](https://ai.google.dev/gemini-api/docs/pricing)
- [Grok developer console](https://console.x.ai)
- [MCP specification](https://modelcontextprotocol.io/specification/2025-11-25)
- [Apple Speech](https://developer.apple.com/documentation/speech)

## Remaining acceptance gates

1. Confirm iOS authorization and subscription eligibility with a real account,
   without any paid API fallback.
2. Implement secure OAuth callback, token verification/renewal and the streaming
   Responses API model adapter; exercise a real subscription inference request.
3. Build and test the iOS transport and speech layer on an actual iPhone, and
   test end-to-end against a configured MCP server.
4. Enable other providers only when their official personal subscription
   authorization mechanisms become available.

The portable host tests cover core behavior, not OAuth, iOS runtime, or a live
provider/server. iOS code has not yet been compiled in Xcode.
