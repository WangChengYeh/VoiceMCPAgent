# VoiceMCPAgent

**跨平台 MCP Tunnel Client Library｜Yoga2 優先｜既有 AI 訂閱優先**

VoiceMCPAgent 不再是一個獨立語音 AI App 或本機 Agent，而是可嵌入 iOS、Android、Windows、macOS App 的 Tunnel Client 函式庫（依序開發，iOS 優先）。第一個整合對象為 [Yoga2](https://github.com/WangChengYeh/Yoga2)（JavaScript 為核心），之後其他具有 Local MCP Server 的 App 也可使用。

使用者在 ChatGPT、Claude、Gemini、Grok 原廠 App 中登入自己的帳戶、使用自己的訂閱額度及原廠語音服務，透過原廠 MCP Connector 控制同一支手機上的 Local MCP Server。不需另外安裝本專案的 App，也不需 Mac／PC 在日常使用時常駐。

**目前進度：OpenAI Go Adapter、Local MCP 工具轉送及 JavaScript／iOS 原生 Bridge 初版；Go 本機模擬測試已通過，尚未完成 XCFramework 實際建置或任何一家實體 iPhone 端到端驗證。Android／Windows／macOS 尚在規格階段。** 舊方向的 C++ Agent、iOS 語音與 CloudSession 信箱已從現行程式樹移除，歷史 commit 保留。尚未變更 Yoga2 原始碼。

## 1. 正式架構

```text
同一支 iPhone
┌──────────────────────────────────────┐
│ ChatGPT / Claude / Gemini / Grok App  │
│ 原廠語音、訂閱登入、Cloud Session      │
└─────────────────┬────────────────────┘
                  │ 原廠 AI 雲端 MCP Connector
                  ▼
        官方 Tunnel 或通用 HTTPS Tunnel
                  ▲
                  │ 手機端主動建立出站安全連線
┌─────────────────┴────────────────────┐
│ Yoga2（第一個整合對象）或其他 iOS App   │
│ JavaScript → Native Bridge             │
│ VoiceMCPAgent Go Library / XCFramework │
│           ↕ Local MCP（localhost）     │
│             App 內的 Local MCP Server  │
└──────────────────────────────────────┘
```

原廠 MCP Connector 是 MCP Client；VoiceMCPAgent 是手機上的 Tunnel Client，而不是另一個 AI Agent。AI 雲端透過隧道送出 MCP tools/list、tools/call，手機函式庫轉送到現有 Local MCP Server，並回傳結果。原廠 Connector 通常無法直接存取 iPhone 的 localhost。

不需要另外架設模型推論服務、重新取得模型 API 金鑰、轉送每一句語音、建立 Routine、複製原廠對話或開啟另一個 Cloud Session。隧道只處理 MCP 通訊，不接管原廠語音與 Session。

## 2. 四家 AI 的 Tunnel Client 官方研究

研究日期：2026-12-27。下列是文件確認結果，**不是 iOS 實測成功清單**。

| AI | 原廠／通用隧道 | 手機端整合可行性 | 既有個人訂閱限制 |
|---|---|---|---|
| ChatGPT | OpenAI Secure MCP Tunnel；官方開源 Go SDK | **最適合優先研究官方 SDK 嵌入**；無正式 iOS 發行版，需編譯、封裝、驗證。現有 HTTP MCP 需 Go transport／adapter | 需個人或組織 Platform 與 ChatGPT workspace 關聯、Tunnel 權限及可用 Connector；建立自訂 MCP 外掛僅 Web，iOS 中使用該外掛與語音仍待驗證。不能保證每種個人方案均支援 |
| Claude | Claude Enterprise MCP Tunnel（cloudflared + Anthropic Gateway/Proxy）；一般自訂遠端 MCP Connector | 官方 Enterprise 部署為容器／企業網路，不能視為手機版 Library。一般使用者優先評估通用 HTTPS Tunnel | Claude Enterprise 官方私有隧道不是一般 Pro／Max 個人訂閱的既有功能；Claude Platform 研究預覽的模型 API 路徑不採用 |
| Gemini | Gemini Apps 自訂 Connected Apps（MCP URL）；另有 Antigravity 的遠端 MCP | 尚未找到 Gemini 個人 App 官方可嵌入 iOS 的 Tunnel Client；通用 HTTPS Tunnel 是候選 | 官方 Gemini 自訂 App 文件目前限制美國、18 歲以上、個人帳戶、History 開啟及英文；需在 Web 新增，再於手機使用。台灣使用者目前不能宣稱可用。Antigravity 另行評估，不混同 Gemini App |
| Grok | Grok 自訂 MCP Connector 官方教學建議 ngrok／Cloudflare Tunnel；Grok Bot 支援遠端 MCP | **ngrok Go SDK** 可作共用候選；需 iOS 實測。未發現原廠個人 iOS 嵌入型專用 Tunnel SDK。企業私網方案另有 Cloudflare／Tailscale | 符合方案及地區才可使用原廠 Connector。Grok Bot 與 Grok 主 App 的資格、工具與語音須分開確認；企業 Cloud Agent 私網功能不等於個人訂閱功能 |

### ChatGPT：原廠 Go SDK 是重要突破

- [openai/tunnel-client](https://github.com/openai/tunnel-client) 為 Apache-2.0 開源 Go 專案，官方提供可嵌入同一個 Go process 的 SDK，而不只是 CLI。
- 官方 SDK 使用 tunnelclient.New(Config, mcp.Transport)；官方範例以 MCP Go SDK 的 NewInMemoryTransports 連接 Go MCP Server。對 Yoga2 現有 HTTP Local MCP，需驗證轉接器或相容 transport，不能直接假定已有 iOS HTTP bridge。
- Secure MCP Tunnel 由手機端向 OpenAI 發出 HTTPS 輪詢，無需公開手機入站連接埠。官方目前發行桌面／伺服器平台，尚無正式 iOS 版本。
- 官方隧道需有效 Tunnel ID 與受限的 runtime API key（Tunnels Read + Use）、組織／workspace 關聯；建立者需管理權限。這是隧道授權，**不是模型推論 API key 的使用方式**。不得要求使用者把模型金鑰交給 Library，不透過 Responses API 呼叫模型；若帳戶／權限或成本不符要求就停用。
- Secure MCP Tunnel 用於私有連線／測試，不支援公開外掛提交與分發；公開外掛需要穩定公開 HTTPS MCP endpoint。先驗證 Yoga2 私有整合，不宣稱可公開發佈給所有 ChatGPT 使用者。

### Claude：企業官方 Tunnel 與一般訂閱不同

- [Claude Enterprise MCP tunnels](https://platform.claude.com/docs/en/agents-and-tools/mcp-tunnels/claude-enterprise/overview) 需 Enterprise 及原廠開通；由 cloudflared、Anthropic 路由／TLS 元件組合，並不是一個現成 iOS Library。
- [Claude Platform MCP tunnels](https://platform.claude.com/docs/en/agents-and-tools/mcp-tunnels/claude-platform/overview) 屬另一路研究預覽，面向 Messages API、Managed Agents；不作個人訂閱方案的替代。
- [Claude 自訂遠端 MCP](https://support.claude.com/en/articles/11175166-get-started-with-custom-connectors-using-remote-mcp) 由 Anthropic 雲端連線，適合經受控 HTTPS Tunnel 到手機 Local MCP，需完成 OAuth／原廠 Connector 設定。

### Gemini：Connected Apps 的區域限制優先於移植

- [Gemini 自訂 Connected Apps](https://support.google.com/gemini/answer/17209137) 支援標準 MCP URL，但目前仍有美國、英文等限制，不承諾台灣個人方案能接入。
- [Antigravity MCP](https://antigravity.google/docs/mcp/) 支援遠端 Streamable HTTP MCP；這是另一個原廠使用介面。先確認符合使用者現有訂閱，再測手機端語音及 Connector，不能用另外付費的 SDK API 代替。

### Grok：原廠明確建議通用 Tunnel

- [Grok Custom MCP server tunneling](https://docs.grok.com/grok/connectors/custom-mcp-tunneling) 明確說明 Grok 不直接連 localhost／私有 IP，建議 ngrok 或 Cloudflare Tunnel 將本機 MCP 透過 HTTPS 暴露給受權 Connector。
- [Grok Bot MCP](https://docs.grok.com/grok-bot/mcp) 支援 Streamable HTTP 等傳輸與 OAuth／靜態 Bearer Header；Bot 個人方案及語音模式是否能使用該外掛，需獨立驗證。
- [Grok Bot 私有網路](https://docs.grok.com/grok-bot/private-networks) 與 [Cloud Agent 私網隧道](https://docs.grok.com/build/agents-window/cloud-agent/private-connectivity) 是不同產品／部署情境，不當成個人 Grok iPhone App 的原生 Tunnel Client。

## 3. 語言與 SDK 決策：JavaScript API + Go Tunnel Core

Yoga2 是 JavaScript 核心（其 package.json 為 ES module，使用 Three.js 等 JS 套件）。**Yoga2 不需要更改程式語言**，也不要求在手機安裝 Node.js。

| 層級 | 選擇 | 理由 |
|---|---|---|
| Yoga2／使用者介面 | JavaScript 或 TypeScript | 延續 Yoga2 的既有工作流程，提供簡單 Promise 式 start/stop/status API |
| Tunnel Core | Go | OpenAI 官方 tunnel-client Go SDK；同一語言可使用 ngrok-go，降低自行重寫協定的成本 |
| iOS Library 發佈 | gomobile bind → XCFramework | 將 Go 以原生 Library 編譯進宿主 App；需 Xcode 開發環境，但終端使用者不需 Mac |
| iOS Native Bridge | Swift 或 Objective-C | 接至 Yoga2 實際的原生 JS bridge；不預設 Yoga2 使用哪一套容器或 framework |
| JavaScript-only 替代 | 暫不採用，保留 PoC 選項 | OpenAI 公開 HTTP wire protocol，可研究用 JS 實作；但需處理安全憑證、WebView 網路限制、請求輪詢、取消／並行、重連與 iOS 生命週期，不能宣稱官方已有 WebView SDK |

底層是否有 JavaScript API？

- OpenAI [wire protocol](https://github.com/openai/tunnel-client/blob/master/docs/protocol.md) 是公開 HTTP 協定，技術上不是非 Go 不可；但查到的官方嵌入式 SDK 是 Go，尚未找到官方 iOS WebView JavaScript Tunnel SDK。
- [ngrok JavaScript SDK](https://ngrok.com/docs/getting-started/javascript) 是 Node.js 套件（有原生二進位依賴），不是能直接匯入一般 WKWebView 的純 JS 客戶端。ngrok 的管理 API 也不等於可建立本機資料通道的 agent。
- [ngrok-go](https://github.com/ngrok/ngrok-go) 是 MIT 開源嵌入式 Go Library；[cloudflared](https://github.com/cloudflare/cloudflared) 是 Apache-2.0 開源 Go CLI，但不存在已確認可直接嵌入 iOS 的官方 SDK。優先驗證 ngrok-go 共用路徑，不硬移植雲端 daemon。
- [gomobile bind](https://pkg.go.dev/golang.org/x/mobile/cmd/gomobile) 支援生成 iOS XCFramework；但這只證明工具鏈有此能力，不表示上述 SDK 已成功在 iOS 編譯或可背景常駐。需檢查依賴、iOS build tags、SDK 版本、license notices 及實機。

### Yoga2 JavaScript 呼叫介面（初版）

```js
// host 端授權、選定 provider 和 Local MCP 後才啟動。
const result = await VoiceMCPAgent.start('user-selected-profile');
const status = await VoiceMCPAgent.status();
await VoiceMCPAgent.stop();
```

初版提供 Promise 式 start／status／stop，以及可注入的 transport（createVoiceMCPAgent）；其他平台沿用相同訊息格式。start 只是接受啟動請求；ready 表示首次 Tunnel poll 成功，不代表即時健康狀態。事件及可公開 connector URL 待實作。憑證存在原生 Keychain 或受保護的宿主儲存，不把明文 token 傳入網頁 JS、模型輸入或工具結果。實際 Yoga2 bridge 和 MCP URL 在整合前確認。

### Tunnel Adapter

1. OpenAI adapter（初版）：使用官方 Go SDK，依公開協定與權限連線，Local MCP 仍由宿主執行。
2. Generic HTTPS adapter（待實作）：使用 ngrok-go 將唯一授權的 Local MCP endpoint 透過受控 HTTPS 通道公開，供符合資格的 Claude／Gemini／Grok（以及可用的 OpenAI 公開 Connector）使用。不得將手機上其他服務或通用 HTTP proxy 暴露出去。隧道帳戶、配額、網域費／流量費可能另計，須使用者明確選擇。

3. Cloudflare Tunnel adapter（備選，待研究）：先確認受支援的嵌入能力及授權方式，不把 CLI 常駐等同於手機 SDK。

通用 adapter 本質是第三方網路通道，不是各家 AI 的原生隧道；只能依各家 Connector 的認證規範建立連線。若不需額外中繼且現有安全 Tunnel 已可存取 Local MCP，可直接註冊該 endpoint，無須多做一層伺服器。

## 4. 跨平台 SDK：Yoga2 共用介面

**同一個 Go Core、同一套 JavaScript API、各平台薄原生 Bridge。** 不為四個 OS 各寫一套 Tunnel Client，也不要求 Yoga2 的 JavaScript 核心改用其他語言。Tunnel provider 與平台是兩個獨立維度。

```text
Yoga2 / 其他宿主的 JavaScript （同一套 API）
   ↓ start(profile) / status() / stop()
Platform Bridge（宿主提供 transport）
   ├─ iOS      → Objective-C / Swift → XCFramework
   ├─ Android  → Kotlin / Java       → AAR + JNI
   ├─ Windows  → 宿主原生 bridge     → Go DLL（C ABI）
   └─ macOS    → Objective-C / Swift → XCFramework 或 dylib
   ↓
共用 Go Tunnel Core → OpenAI / ngrok / Cloudflare Adapter
   ↕
宿主既有 Local MCP Server（loopback）
```

| 平台 | 預定交付 | JavaScript 對接 | 狀態 |
|---|---|---|---|
| iOS | XCFramework（arm64 device、simulator） | WebKit message handler 或宿主原生 bridge | 優先；原生 bridge 初版，未完成 Xcode 建置／實機 |
| Android | AAR（gomobile bind、JNI，優先 arm64，另驗證 x86_64 emulator） | 宿主的 JS-to-Kotlin/Java bridge | 規劃 |
| Windows | DLL + C header（Go c-shared；先 x64，再 ARM64） | 宿主的 JS-to-native bridge | 規劃 |
| macOS | XCFramework 或 dylib（arm64 / x86_64） | WebKit 或宿主原生 bridge | 規劃 |

不假設 Yoga2 桌面與手機採用同一容器或同一套 bridge。先驗證各 OS 的 Yoga2 實際 host，再提供對應整合層。Go 核心不依賴 WebKit、Android 或 Windows UI；不把平台專屬 API 放入 MCP 轉送邏輯。各平台憑證分別交由宿主管理（如 Keychain、Android Keystore、Windows Credential Manager），JS 只能使用授權的 profile ID；不提供明文密鑰給 JS。

Android 背景執行須符合系統 foreground service 與使用者可見的限制；Windows / macOS 僅在宿主程序仍執行時維持連線，睡眠、登出及網路切換仍須測試。跨平台不等於已驗證可長期背景運行。

## 5. iOS 生命週期：最大技術風險

Go Library 在宿主中執行，**無法繞過 iOS App 的背景暫停機制**：當使用者切到原廠 AI App 時，Yoga2 可能被暫停，以致 Tunnel 與 Local MCP 都不再回應。一般背景完成任務時間有限，不是長期 daemon；禁止濫用背景音訊、VoIP、定位等模式維持程序。

優先測試反向操作：原廠 App 開啟合法支援的背景語音，再切到 Yoga2 前景，讓本機 MCP 與 Tunnel 持續運行。ChatGPT 有 Background conversations，Gemini Live 有背景聊天，但能否在該語音模式中同時使用自訂 MCP Connector、Claude／Grok 是否支援相同場景，**必須逐家實機測試**。若不可行，明確標示不支援，不宣稱四家皆可持續語音控制。

參考：[Apple 背景執行](https://developer.apple.com/documentation/uikit/extending-your-app-s-background-execution-time)、[App Store Review Guidelines 2.5.4](https://developer.apple.com/app-store/review/guidelines/)、[ChatGPT Voice](https://help.openai.com/en/articles/20001274-chatgpt-voice)、[Gemini Live iOS](https://support.google.com/gemini/answer/15274899?co=GENIE.Platform%3DiOS)、[Claude Voice](https://support.claude.com/en/articles/11101966-use-voice-mode)、[Grok Bot Mobile](https://docs.grok.com/grok-bot/mobile)。

## 6. 安全與額度

- 只使用使用者原廠 App 已授權／已包含的 AI 訂閱能力；不呼叫另行付費的模型、Realtime、Live 或 Voice API，不提供 BYOK 推論備援。不使用其他使用者的憑證、私有 API 或未授權 OAuth client。
- Tunnel 本身的受限授權與 AI 推論計費不同；不承諾所有方案免費或無額外網路成本。若需購買付費 AI 用量或方案不符，停用。
- 使用者選擇單一／明確允許的 Local MCP 服務，工具最小權限，具副作用的操作由宿主與原廠確認；不得僅因 Tunnel 已認證而無條件公開資料或允許任意工具執行。
- HTTPS/TLS：使用正常驗證的 HTTPS，禁止繞過憑證驗證。憑證以 Keychain／受保護儲存隔離，提供撤銷、停止、逾時及重新連線；日誌不記錄 token、個人內容。
- 不宣稱 MCP Session ID 等於 AI 對話 Session ID。AI 對話由原廠保管；只驗證在同一原廠對話內連續語音操作本機 MCP，不重啟 Agent。

## 7. 下一步與驗收

1. 以 OpenAI 官方 Go SDK 建立最小 Tunnel adapter，連到測試 Local MCP；測試初始化、工具列表、一個唯讀工具、取消與逾時。
2. 在 macOS/Xcode 執行 gomobile bind 生成 iOS XCFramework，驗證 arm64 device 與 simulator；記錄 framework 大小、常駐記憶體及耗電。現階段沒有可信大小數據。
3. 優先與 Yoga2 整合其 JavaScript → 原生 bridge；不改它的 JS 核心、不新增獨立操作 App。取得 Yoga2 原生容器的整合資訊後才修改該 repository。
4. 選擇符合資格的 ChatGPT 帳戶，建立私有 Connector，驗證 iPhone 上原廠對話 → Tunnel → Yoga2 Local MCP → 結果回傳。測試背景語音且 Yoga2 前景，以及反過來的暫停／恢復。
5. 實作及驗證 ngrok-go adapter，依 Claude、Gemini、Grok 的原廠資格與 Connector 設定逐家測試。若沒有官方個人方案可行路徑或區域限制，記錄阻擋原因，不以付費 API 假裝成功。
6. 每家至少三次同一原廠 Cloud Session 的語音 MCP 工具操作，確認使用原訂閱額度、沒有另外模型 API 帳單、沒有 Mac／PC 常駐、MCP 仍在 iPhone。記錄連線／語音／計費三項各自結果。

7. iOS 介面穩定後，以相同 JavaScript API 擴充 Android AAR、Windows DLL、macOS Library；各平台先通過本地 MCP 測試，再驗證與 Yoga2 原生容器整合及實際 Connector。

### 初版原始碼與建置

- `mobile/`：平台無關的 Go Client 與 OpenAI adapter（package 名稱為 gomobile 綁定用途；不是 iOS 專屬）。
- `javascript/voice-mcp.mjs`：共用 Promise API；預設 transport 為 WebKit，可由宿主注入其他平台 transport。
- `native/VMATunnelBridge.h/.m`：iOS WebKit bridge 初版；宿主提供使用者授權、可信 origin 檢查、profile resolver。
- `scripts/build-ios.sh`：macOS/Xcode 產生 iOS XCFramework。
- `.github/workflows/ios.yml`：Go／JS 測試與 macOS/Xcode 建置流程。

```sh
go test -race ./mobile
node --test javascript/voice-mcp.test.mjs
# macOS + Xcode；Go 1.27.5
bash scripts/build-ios.sh
```

本機模擬驗證包含生命週期、loopback 與工具 allowlist 限制、Local MCP 認證、三次同一 MCP 連線工具呼叫，以及官方 SDK 初始化；沒有使用真實帳戶或付費模型 API。Linux 開發環境不能驗證 Xcode 編譯；CI 產物及 iPhone 實機結果須另行確認。現階段沒有任何一家完成上述雲端語音／原訂閱額度端到端驗收。
