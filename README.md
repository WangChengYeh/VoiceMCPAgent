# VoiceMCPAgent

**原有 AI 訂閱優先 · 同一個雲端 Session · 語音 · MCP**

以 C++17 為核心、iPhone 為第一個目標平台的輕量 AI Agent 客戶端。
讓已訂閱 ChatGPT、Claude、Gemini 或 Grok 的使用者，在 iPhone 使用麥克風與既有雲端 Agent 持續對話，透過 MCP 操作使用者指定的服務（例如 Yoga 3D City）。

**目前為開發中的 SDK，尚未完成可安裝的 iOS App，也尚未驗證任何一家可由本 App 自動接續同一個真實 Cloud Session。**

## 1. 產品規格

| 項目 | 規格 |
|---|---|
| 語言 | C++17；iOS 平台整合使用 Objective-C++ |
| 平台 | iOS 16+，未來可移植到 Android |
| Agent | 優先使用各家既有雲端 Agent，而非在手機內執行 CLI 或 LLM |
| Session | 每次選定原廠 Cloud Session 後持續對話，保留原廠上下文；不因每句語音而建立新 Session |
| 登入 | 原廠官方授權流程／官方 App 登入；依方案及第三方整合權限判定 |
| 計費 | 僅允許既有訂閱包含的用量；不使用另外計費的模型 API（包括 BYOK） |
| 語音 | iPhone 麥克風、語音辨識 STT、語音合成 TTS；初期按住說話 |
| MCP | iPhone 與雲端 Agent 可透過經授權的 MCP 工具交換文字及結果 |
| 日常使用 | 不依賴 Mac、PC、常駐 CLI 或自行架設的模型推論服務 |
| 部署 | 如需 MCP Relay，須有雲端 Agent 能連到的 HTTPS 端點；部署或網路費用可能另計 |

## 2. 四家 AI 的研究結果

研究日期：2026-12-27。下表區分原廠可用功能與本專案可整合能力；不將原廠 App 能繼續對話誤認為第三方 App 有 Session API。

| AI | 原廠雲端 Agent／Session | 原訂閱額度 | 第三方 iPhone App 接續同一 Session | MCP 研究方向 |
|---|---|---|---|---|
| ChatGPT / Codex | 原廠雲端工作與聊天 | 符合資格的訂閱支援原廠服務；SIWC 開源預覽可使用方案額度 | 尚未找到公開的既有 Codex Cloud Session 接續及回覆串流介面；SIWC 可持續本機上下文，但不是既有持久 Cloud Session | 原廠自訂 MCP 整合待驗證；SIWC 可由 iPhone 執行本機 MCP 工具，不能當成雲端 MCP |
| Claude | Claude Code on the web | 符合資格的方案可使用 Claude Code；Routine trigger 計入 Claude Code 額度 | 官方 App／Web／CLI 可接續；尚未發現可直接由自製 iOS App 接續及讀取同一 Session 的公開介面 | 優先實驗同一雲端 Session 呼叫遠端 MCP |
| Gemini | Google Antigravity Remote Agents | 依符合資格的個人方案及限制 | 原廠支援雲端工作接續；尚未找到自製 iOS App 可直接使用個人訂閱的 Session API | 官方遠端 MCP，測試同一 Session 收發 |
| Grok | Grok Bot 雲端電腦與 Bot 對話 | 符合資格的訂閱共享原廠用量 | 官方 App 可透過 deep link 開啟指定 Bot，需使用者送出；尚未找到第三方自動接續／串流回覆 API | 官方遠端 MCP，測試同一 Bot 內的對話交換 |

### Claude Routine 不是持續語音對話 API

- 官方 Routine API 每次觸發會建立新的 Session，而非向舊 Session 加入一句話。
- 每個 Routine 每小時最多 30 次、每帳戶每小時最多 100 次。
- 回傳 Session ID／網址，不直接串流 AI 回覆；觸發專用 token 不提供讀取／接續 Session 的能力。
- 因此最多只把 Routine 當作使用者主動啟動新 Session 的候選方案，**不可每句話觸發一次**。
- 官方 CLI 可使用 `claude -p "message" --cloud <session-id>` 接續指定雲端 Session，但該命令需要支援 CLI 的已登入環境，並不提供本 App 所需的回覆串流。

### 其他限制

- OpenAI SIWC（Sign in with ChatGPT）預覽：符合資格時使用既有方案額度；HTTP Responses 需由客戶端保留並重送歷史，WebSocket 的延續限同一連線，不能宣稱已接到原有持久 Cloud Session。預覽不支援 hosted MCP 或音訊。
- Gemini Antigravity SDK 的開發者 API key／Cloud ADC 等授權不能當作 Gemini 個人訂閱整合。
- Grok Bot deep link 只能開啟指定 Bot、預填文字（有限制）並由使用者送出，不能當成自動對話與回覆 API。Webhook 觸發也不是持續對話 API。
- 各家額度、區域、方案權限及額外用量設定會改變；若無法確認僅消耗原有包含額度，停用該路徑。不啟用額外付費、API key 備援、私有端點或未授權的登入憑證。

詳見[雲端 Session 研究與驗證計畫](docs/cloud-session-research.md)。

## 3. 目標架構

```text
 iPhone / VoiceMCPAgent
 ┌───────────────────────────────┐
 │ 麥克風 → STT → C++ Session 管理 │
 │ 喇叭   ← TTS ← 已對應的文字回覆 │
 │ 官方登入／Session 選擇／停止    │
 └──────────────┬────────────────┘
                │ HTTPS / MCP（手機角色）
                ▼
       MCP Relay（不執行 AI 推論）
       Session 綁定／Turn ID／信箱
                ▲
                │ HTTPS / MCP（Agent 角色）
 ┌──────────────┴────────────────┐
 │ 使用者既有的原廠 Cloud Session   │
 │ ChatGPT / Claude / Gemini / Grok │
 │               │                │
 │        使用者授權的 MCP 工具    │
 └────────────────────────────────┘
```

另保留原有 C++ 本機 Agent/MCP client 作為獨立的訂閱授權研究路徑；不得在 Cloud Session 不可用時自動切換。手機端及 Agent 端使用不同權限的 Relay 憑證，Session ID 不是憑證。

### 同一 Session 的雙向通訊（實驗性設計）

1. 使用者在官方介面登入並選擇既有 Cloud Session，授權該 Session 使用 Relay。
2. 手機將辨識後的文字送到 `voice_submit`。
3. 活躍的雲端 Agent 呼叫 `voice_receive`，取得一則文字及 Turn ID。
4. Agent 在原 Session 中處理請求；必要時呼叫使用者授權的其他 MCP 工具。
5. Agent 以 `voice_reply` 送回同一 Turn ID 的文字。
6. 手機透過 `voice_poll` 取得回覆、TTS 播放並以 `voice_ack` 確認。
7. 下一句語音仍綁定同一原廠 Session；使用者可隨時停止。

**重要：MCP 本身沒有通用的「從外部主動喚醒任意 Agent 並送入新對話」功能。** 上述方式依賴原廠活躍 Agent 主動呼叫 MCP。若 Session 已停止、工具逾時、Agent 不再主動呼叫或原廠禁止此用途，App 必須顯示需在原廠介面接續／重新授權；不能宣稱已實現全自動、永遠在線的語音對話，也不能自動開新 Session 或無限輪詢。

Relay 目前只有 C++ 信箱核心與 MCP 工具 schema；尚無對外 HTTP Server、角色認證、部署或原廠整合。每個信箱只允許一個未完成的 Turn，等待最多 10 秒；關閉可解除等待。這是本專案設定，不表示原廠允許相同等待時間。

## 4. 語音及安全

- 初期使用 Apple Speech 辨識，優先本機辨識；若需網路辨識，必須經使用者允許。
- 使用 AVSpeechSynthesizer 播放，未來可替換更高品質的本機 TTS。暫不使用另外收費的原廠 Realtime／Live／Voice API。
- 麥克風必須經授權並由使用者啟動，取消時停止。
- 登入憑證以 Keychain 保護（尚待完成），不同 Provider、帳戶及 MCP 角色隔離。
- Relay 只保存必要的暫時文字；輸入及輸出視為不可信資料。不將帳密或 token 交給模型。
- MCP 工具執行需符合使用者授權；危險或有外部副作用的操作應另行確認。
- 不繞過原廠額度或安全限制，不借用他人 OAuth client ID，不讀取原廠 App 的 cookie／私有 token。

## 5. 開發進度

| 元件 | 狀態 |
|---|---|
| C++ Agent / MCP Client | 已有歷史、有限工具呼叫迴圈、確認機制、MCP 初始化、工具列表與呼叫 |
| C++ CloudSession | 已有固定 Session ID、單一 Turn、雙向信箱、逾時／關閉、角色分離工具 schema 與單元測試 |
| MCP Relay Server | 尚未實作 HTTPS／MCP wire dispatch、身分驗證、部署 |
| iOS 麥克風／STT／TTS | 初版 Objective-C++，尚未在 iPhone 編譯及實測 |
| iOS MCP HTTPS | 初版有限 JSON／SSE POST；長連線、重連、MCP OAuth 待做 |
| ChatGPT 訂閱授權 | OAuth URL、callback 驗證、PKCE 交換表單與 scope 檢查已有核心；瀏覽器、token HTTP、OIDC 完整驗證、Keychain、真實推論待做 |
| SSE | 已有增量文字事件解析器；尚未接上原廠模型及 iOS 串流 |
| 四家 Cloud Session adapter | 官方文件研究完成初版；未完成任何一家端到端對接 |
| iOS 成品 App | 尚未完成 |

## 6. 驗收標準與下一步

每家必須獨立驗證，不能用一家的成功代替另外三家：

- 在實體 iPhone 以符合資格的原訂閱登入；確認不產生額外模型 API 費。
- 選擇或啟動一次原廠 Cloud Session；至少連續三句語音皆使用同一個原廠 Session ID，且確認上下文保留。
- Agent 呼叫 MCP 工具接收文字，執行使用者授權的外部工具，回傳結果並由手機播放。
- 測試閒置後接續、取消、逾時、斷線及額度耗盡；不自動重觸發 Routine 或建立新 Session。
- 沒有官方可行方案就明示不支援，不聲稱完成。
- 下一步：實作具分離憑證的 MCP Relay wire server，逐家透過其官方雲端介面測試。完成後再做 iOS Session UI 與完整語音流程。

## 7. 建置

可攜式 C++ 測試：

```sh
make test
```

開發期間在 macOS / Xcode 編譯 iOS 靜態函式庫（終端使用者日常操作不需 Mac）：

```sh
cmake -S . -B build/ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 -DBUILD_TESTING=OFF
cmake --build build/ios --config Release
```

目前僅有主機端 C++ 單元測試，不代表 iOS 或原廠服務已通過驗證。參見 [iOS 整合](ios/Integration.md)。

## 8. 官方文件

- [OpenAI：Sign in with ChatGPT](https://developers.openai.com/siwc/token-sharing-open-source)、[預覽限制](https://developers.openai.com/siwc/token-sharing-open-source/preview-limitations)
- [Anthropic：Claude Code on the web](https://code.claude.com/docs/en/claude-code-on-the-web)、[Routine API](https://platform.claude.com/docs/en/api/claude-code/routines-fire)
- [Google：Antigravity Remote Agents](https://antigravity.google/docs/remote-agents/)、[MCP](https://antigravity.google/docs/build-mcp-servers/)、[SDK 授權](https://antigravity.google/docs/sdk/authentication/)
- [xAI：Grok Bot deep links](https://docs.grok.com/grok-bot/deep-links)
- [MCP 規範](https://modelcontextprotocol.io/specification/2025-11-25)
- [Apple Speech](https://developer.apple.com/documentation/speech)
