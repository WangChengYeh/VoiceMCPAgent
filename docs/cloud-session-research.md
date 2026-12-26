# 同一雲端 Session 的研究與驗證

2026-12-27；此文件記錄官方能力與待驗證假設，而不是整合成功報告。

## 共用驗證程序

1. 使用者在原廠介面以自己的個人訂閱登入；確認方案可用、額外計費已關閉。
2. 取得原廠可見的 Session ID，記錄啟動次數。Bot ID 並非必然等於對話 Session ID。
3. 安裝使用者授權的遠端 MCP Relay，兩角色有不同最小權限憑證，將兩端綁定同一 Session。
4. 在原廠 Session 中請 Agent 呼叫一次 voice_receive，若收到訊息則處理並 voice_reply；若閒置則停止，不要求無限呼叫。
5. 手機送出第一個請求，取回回覆。接著第二、第三個請求測試上下文及原廠 Session ID；如果原廠需要人手接續，明示此限制。
6. 驗證閒置、取消、原廠工具超時、重複請求、Session 錯配、限額及原廠禁止的動作；停用不可行整合。
7. 檢查原廠用量和額外費用。測試不能用付費開發者 API 模擬訂閱能力。

## 各家路徑

| 供應商 | 優先實驗 | 若無法持續 |
|---|---|---|
| ChatGPT | 在原廠支援的 Cloud Session 檢查自訂遠端 MCP 工具能否接收及回覆；另獨立驗證 SIWC 的本機上下文和本機 MCP（非同一原廠持久 Session） | 原廠介面手動續談或標記不可用 |
| Claude | 在 Claude Code on the web 的同一 Session 安裝遠端 MCP，從原廠 App/Web 接續。Routine 僅可做一次性啟動研究 | 停止，不逐句 fire |
| Gemini | Antigravity Remote Agent 上加入遠端 MCP，測試原廠接續及用量 | 不切換 Gemini API 或 Antigravity SDK 開發者授權 |
| Grok | 在指定 Grok Bot 裝上遠端 MCP，測試同一 Bot 對話是否確實保留 Session ID；官方 deep link 是手動入口候選 | 不以 webhook 代替對話 API，不自動送出 deep link |

官方依據見 README。尚未取得四家真實 Session 或執行登入測試。

## MCP Relay wire contract（待實作）

- agent role：voice_receive、voice_reply；phone role：voice_submit、voice_poll、voice_ack、voice_close。
- 每一憑證在 server 端綁定 provider/account/session/role；禁止從模型參數決定授權範圍。HTTPS，撤銷及到期。
- Turn ID 使用十進位字串（避免 JSON 數字精度問題）；單一未完成回合；回覆錯配、空內容、超長文字拒絕。
- 收訊／取回覆最多等待 10 秒；逾時回傳 idle，關閉回傳 closed。不自動重新啟動 Agent。
- 同一 in-flight turn 的重複 receive 回傳同一 ID，重複相同 reply 在 ack 前可安全重送；這不是跨重啟的 exactly-once，手機 submit/ack 也尚未具備網路冪等性，禁止自動重試。
- 工具呼叫只用結構化資料，禁止憑證進入模型輸入、工具結果或記錄。工具列表與 role 權限由 server 強制執行。
- MCP 不保證雙向即時對話：Relay 只能交付已由原廠 Agent 主動請求的訊息。必要時需原廠介面手動接續。
- C++ 信箱為記憶體內原型，未實作 wire server、身份認證、持久化、跨進程或原廠 Session 綁定證明。不得作為已上線 Relay。
