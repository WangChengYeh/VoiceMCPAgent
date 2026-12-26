# VoiceMCPAgent

**Subscription First · Voice First · MCP Only**

A lightweight C++17 SDK for voice-controlled AI agents, initially targeting iPhone.
Connect an existing AI subscription when officially supported, speak to the agent,
and let it call user-authorized MCP tools. No Mac, PC, coding-agent CLI, or
developer-operated inference server should be required for normal use.

> 專案目標：已經訂閱 ChatGPT、Claude、Gemini 或 Grok 的使用者，優先使用自己的既有訂閱額度，直接在 iPhone 上透過麥克風與 AI Agent 互動，並透過 MCP 控制外部 App（例如 Yoga 3D City）。若原訂閱不支援第三方整合，必須明確告知；可另外選擇官方 API Key，但不得自動切換或隱藏額外費用。

**Development status:** initial SDK implementation, not yet a production-ready or
standalone iOS app. The capability targets below are not a claim that all features
are implemented today.

## 1. Product requirements

| Requirement | Specification |
|---|---|
| Core language | C++17; platform-independent agent and MCP interfaces |
| First platform | iOS 16+; Objective-C++ adapters for Apple system frameworks |
| Runtime | Agent loop, conversation, tool discovery and tool execution on the iPhone |
| AI inference | Cloud model from the user's selected provider; not a local LLM |
| Authentication | Official user subscription authorization first; optional, explicitly selected official user API key mode |
| Voice input | Microphone, speech-to-text, push-to-talk initially |
| Voice output | Text-to-speech; natural native voice where available |
| MCP | Client only; Streamable HTTP, tool discovery and invocation |
| Integration | Embeddable SDK for any app; Yoga 3D City is one possible host, not a dependency |
| Other platforms | Not in the initial scope; portable C++ core should allow future adapters |

## 2. Four AI providers

The priority is to support each provider as far as its **official** interfaces
allow, even if its consumer subscription cannot be used. Do not impersonate
another client, reuse private consumer endpoints, or extract browser sessions.

**Subscription quota means the allowance associated with the user's existing
consumer subscription, not API credits, a free developer tier, or API billing
linked to the same email account.**

### Provider capabilities and billing

This table describes documented service capabilities and target SDK features,
not completed implementation. Status is based on the public documentation
available as of 2026-12-27 and is subject to provider changes.

| Capability | ChatGPT / OpenAI | Claude / Anthropic | Gemini / Google | Grok / xAI |
|---|---|---|---|---|
| Existing personal subscription quota via a third-party native iOS app | **Conditional**: eligible accounts and approved/open-source integration | **Not supported** by a documented native iOS subscription inference API | **Not supported**; consumer plans and developer API quotas are separate | **No documented public support** found |
| Official external subscription authorization | Sign in with ChatGPT plan usage | Claude Code subscription login does not provide a native iOS SDK route | No documented consumer-plan inference OAuth for third-party apps | No documented consumer-plan inference OAuth for third-party apps |
| Optional official user API key mode | Yes; separately billed | Yes; separately billed | Yes; free or paid API quota depending on eligibility | Yes; separately billed |
| Provider-native speech-to-speech API | Realtime API, separate API usage | No public native realtime voice API identified | Live API; eligible models may have a free developer tier | Voice API, separate API usage |
| Native speech-to-speech using personal subscription quota in this SDK | Not supported by the documented plan-usage flow | Not supported | Not supported | No documented support |
| iOS microphone + system STT/TTS | Target | Target | Target | Target |
| Function calling through the official inference interface | Target | Target | Target | Target |
| Local MCP tool execution | Target | Target | Target | Target |

Claude's official Linked Billing can bill an eligible customer's Claude API
organization; it does **not** turn a Pro/Max subscription into Messages API
quota. Claude Code can use subscription credentials on supported operating
systems, but there is no official native iOS binary to embed.

**Do not confuse a provider's own mobile app voice mode with voice API access
for third-party apps.** Subscription authorization can have account, app,
workspace, model, region and usage restrictions. A successful identity login
alone does not establish inference entitlement.

### Billing and provider selection rules

- The default is subscription-only mode. Ask the user to authorize plan
  usage through the provider's official flow, where available.
- Clearly display **Subscription quota**, **Separate API billing / API key**,
  or **Unavailable** before connecting or initiating inference.
- Where subscription usage is unavailable, show the limitation honestly.
  Offer optional bring-your-own API key (BYOK) only as a distinct mode with
  explicit user opt-in and a clear billing notice.
- A free developer tier is not subscription quota and is not guaranteed.
- Never silently fall back to a paid API, switch provider, upgrade an account,
  share one user's credentials, or charge the host app's developer account.
- A user's eligible plan may use included allowances or available credits as
  governed by their provider settings; do not promise unlimited or zero-cost use.
- If permission, quota, or credentials are unavailable, stop the request and
  show an actionable error. Do not bypass account or rate limits.

## 3. Voice requirements

The same voice interface should work with all four providers.

- **Microphone:** user-initiated recording, permission prompts, stop/cancel.
- **STT:** Apple Speech as the initial implementation. Prefer on-device
  recognition when the device/language supports it; network recognition
  requires explicit user choice.
- **TTS:** Apple AVSpeechSynthesizer initially. A higher-quality on-device TTS
  adapter may be added later; no bundled neural voice model is required.
- **Native realtime voice:** optional provider-specific adapters when officially
  available (OpenAI Realtime, Gemini Live, Grok Voice). These may require
  separate API billing; do not treat them as included subscription usage.
- Push-to-talk is the initial voice UX. Interruption, streaming playback and
  full-duplex voice are later acceptance targets where supported.
- No microphone access without the user's permission; stop capture on cancel.
  Do not send raw audio to a service unless the user selected that voice mode.

## 4. Architecture

```text
iOS host app (microphone / speaker / account chooser)
                     |
           Voice engine (STT / TTS)
                     |
           C++ Agent Core
       Conversation + Tool Calling
           /                  \
  Provider adapters        MCP Client
    OpenAI                 Streamable HTTP
    Anthropic              initialize
    Google                 tools/list
    xAI                    tools/call
           |                  |
       Cloud AI      User-selected MCP server
                       e.g. Yoga 3D City
```

For text-based providers, the agent transcribes speech, sends the text and
authorized tool descriptions to the selected provider, executes approved MCP
calls locally, returns their results to the model, and speaks its response.
Native voice adapters may combine speech input and output while preserving
the same tool approval and billing boundaries.

### C++ and iOS responsibilities

- C++: provider abstraction, bounded agent loop, conversation state, MCP
  protocol, tool dispatch and explicit approval, portable tests.
- Objective-C++ / Apple system frameworks: HTTPS, browser authorization,
  Keychain, microphone and speech synthesis.
- Keep provider access credentials separate from MCP server credentials.
  Store authorized credentials in protected local storage, never in source,
  logs or tool inputs.
- MCP servers are user-configured. Discover tool schemas and validate tool
  calls against the available inventory. Treat server/tool results as
  untrusted data. Require explicit approval for tool execution; no implicit
  authorization from model output.
- No provider-hosted MCP service is required: the iPhone is the MCP client.

## 5. Explicitly out of scope

- Shell, Terminal, Git client or source code editing.
- General-purpose file manager, browser automation or computer use.
- Code interpreter, Python/Node.js runtime, or coding-agent CLI embedding.
- Bundled large language model weights.
- Backend service for ordinary inference or a developer-funded API proxy.
- Provider-specific features unrelated to subscription authentication,
  voice or MCP tool calling.

## 6. Current implementation

The following reflects the source currently committed to this repository.

| Component | Status |
|---|---|
| C++17 Agent Core | Implemented: provider metadata, conversation and bounded tool loop with call approval |
| C++ MCP client | Implemented: initialization, protocol version negotiation, paginated tool listing and tool calls |
| iOS MCP transport | Initial HTTPS implementation; finite POST JSON/SSE responses; long-lived streams, reconnect, notifications beyond initialization and MCP OAuth pending |
| iOS microphone/STT | Initial push-to-talk implementation; permission handling; not yet compiled or tested on iPhone |
| iOS TTS | Initial system speech implementation; not yet compiled or tested on iPhone |
| ChatGPT subscription authentication | Authorization URL builder; full callback/token exchange, OIDC verification, refresh and Keychain integration pending |
| ChatGPT model API | Pending: model catalog, Responses SSE, tool calling with subscription credentials |
| Claude / Gemini / Grok | Capability metadata only; official API key adapters pending |
| Native realtime voice / local neural TTS | Not implemented |
| User-facing iOS demo app | Not implemented |
| Portable C++ host tests | Initial tests passed; these are not live provider, iOS or end-to-end tests |

## 7. Build and test

Run portable unit tests on a host C++ compiler:

```sh
make test
```

On macOS with Xcode and CMake, build the iOS device static library:

```sh
cmake -S . -B build/ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 -DBUILD_TESTING=OFF
cmake --build build/ios --config Release
```

This build command is a development instruction; the current iOS sources have
not yet been verified using Xcode. See [iOS integration](ios/Integration.md).

## 8. Acceptance criteria

1. A user with an eligible existing ChatGPT subscription can authorize the
   app, see available models, and complete an inference request without an
   API key or separate paid fallback. Verify on a physical iPhone.
2. Other providers implement their official available integration routes,
   clearly distinguish personal subscription availability from BYOK, and
   can never silently switch billing modes.
3. On iPhone, a user can grant microphone permission, speak a request, approve
   a discovered MCP tool call, receive its result and hear the model's reply.
   No Mac or PC is needed for normal operation.
4. Credentials are protected and isolated per provider/account; renewal,
   sign-out and quota errors work without leaking or misusing credentials.
5. Portable tests, iOS builds, physical-device voice tests and a real MCP
   server test pass. Provider-native voice availability and billing are
   verified independently before enabling those adapters.

## 9. Official references

- [OpenAI: Sign in with ChatGPT plan usage](https://developers.openai.com/siwc/token-sharing-open-source)
- [OpenAI: Registration and sign-in](https://developers.openai.com/siwc/token-sharing-open-source/sign-in)
- [OpenAI: Models and inference](https://developers.openai.com/siwc/token-sharing-open-source/models-and-inference)
- [OpenAI: Plan-usage preview limitations](https://developers.openai.com/siwc/token-sharing-open-source/preview-limitations)
- [OpenAI: Realtime API](https://developers.openai.com/api/docs/guides/realtime)
- [Anthropic: Claude Platform Linked Billing](https://platform.claude.com/docs/en/manage-claude/oauth-apps/linked-billing)
- [Anthropic: Claude Code supported platforms](https://code.claude.com/docs/en/setup)
- [Google: Gemini API pricing](https://ai.google.dev/gemini-api/docs/pricing)
- [Google: Gemini Live API](https://ai.google.dev/gemini-api/docs/live)
- [xAI: Developer console](https://console.x.ai)
- [xAI: Voice API](https://docs.x.ai/docs/guides/voice)
- [MCP specification](https://modelcontextprotocol.io/specification/2025-11-25)
- [Apple Speech](https://developer.apple.com/documentation/speech)
