R"HTML(
<!DOCTYPE html>
<html lang="zh-Hant">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<link rel="icon" href="data:,">
<title>Kanade 設定</title>
<style>
  :root {
    color-scheme: dark;
    --bg: #101218;
    --panel: #1a1e28;
    --panel-alt: #141821;
    --input-bg: #0c0f15;
    --line: #2c3344;
    --border-strong: #5c677d;
    --text: #f3efe6;
    --muted: #a5afc2;
    --accent: #8eb6ff;
    --accent-bg: #1c2c47;
    --held: #f0c36a;
    --held-bg: #362c14;
    --bad: #ff8f8f;
    --bad-bg: #36191d;
    --ok: #8fd0a8;
    --ok-bg: #163324;
    --save-bg: #1e6b40;
    --save-border: #389e65;
    --target-size: 24px;
  }
  @media (pointer: coarse) {
    :root { --target-size: 44px; }
  }
  * { box-sizing: border-box; }
  html {
    scroll-padding-top: calc(4.5rem + env(safe-area-inset-top, 0px));
  }
  body {
    margin: 0;
    background: var(--bg);
    color: var(--text);
    font-family: "Segoe UI", "Yu Gothic UI", "Noto Sans TC", "Noto Sans JP", sans-serif;
    line-height: 1.5;
    overflow-wrap: break-word;
  }
  :where(a, code) { overflow-wrap: anywhere; }
  :where(h1, h2, h3) { text-wrap: balance; }
  :where(p, li) { text-wrap: pretty; }
  :where(
    button,
    select,
    textarea,
    input:not([type="checkbox"], [type="radio"]),
    [role="button"],
    label:has(input[type="checkbox"], input[type="radio"])
  ) {
    min-block-size: var(--target-size);
    min-inline-size: var(--target-size);
  }
  :where(button, input, select, textarea) {
    font: inherit;
    font-size: max(1rem, 1em);
    color: var(--text);
  }
  :where(button, input, summary, [tabindex]):focus-visible {
    outline: 3px solid var(--accent);
    outline-offset: 2px;
  }
  .visually-hidden:where(:not(:focus-within, :active)) {
    position: absolute !important;
    clip-path: inset(50%) !important;
    overflow: hidden !important;
    width: 1px !important;
    height: 1px !important;
    margin: -1px !important;
    padding: 0 !important;
    border: 0 !important;
    white-space: nowrap !important;
  }
  .hidden { display: none !important; }

  /* Compact persistent top bar (<12% viewport height) */
  .top-bar {
    position: sticky;
    top: 0;
    z-index: 10;
    background: rgb(26 30 40 / 0.96);
    backdrop-filter: blur(8px);
    border-block-end: 1px solid var(--line);
    padding-block: max(0.5rem, env(safe-area-inset-top, 0px)) 0.5rem;
    padding-inline: max(0.875rem, env(safe-area-inset-left, 0px)) max(0.875rem, env(safe-area-inset-right, 0px));
  }
  .top-bar-inner {
    max-width: 52rem;
    margin: 0 auto;
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    justify-content: space-between;
    gap: 0.5rem 0.75rem;
  }
  .brand-group {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    gap: 0.5rem 0.625rem;
    min-inline-size: 0;
  }
  .top-bar h1 {
    margin: 0;
    font-size: 1.125rem;
    font-weight: 700;
    letter-spacing: 0.02em;
  }
  .badge {
    display: inline-flex;
    align-items: center;
    gap: 0.25rem;
    font-size: 0.8125rem;
    line-height: 1.2;
    padding: 0.2rem 0.55rem;
    border-radius: 999px;
    border: 1px solid var(--line);
    background: var(--panel-alt);
    color: var(--muted);
    white-space: nowrap;
  }
  .badge.saved {
    border-color: #3d6c53;
    background: var(--ok-bg);
    color: var(--ok);
  }
  .badge.dirty {
    border-color: #8c6e26;
    background: var(--held-bg);
    color: var(--held);
    font-weight: 600;
  }
  .top-actions {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    gap: 0.5rem;
  }
  button {
    appearance: none;
    border: 1px solid var(--border-strong);
    background: #242a38;
    color: var(--text);
    border-radius: 8px;
    padding: 0.45rem 0.85rem;
    cursor: pointer;
    line-height: 1.25;
  }
  button:hover:not(:disabled) { border-color: var(--accent); }
  button:disabled { opacity: 0.48; cursor: default; }
  .btn-primary {
    background: var(--save-bg);
    border-color: var(--save-border);
    font-weight: 600;
  }
  .btn-danger {
    background: transparent;
    color: #ffb8b8;
    border-color: #9e4b4b;
  }
  .btn-ghost {
    background: transparent;
    border-color: var(--line);
    color: var(--muted);
    font-size: 0.875rem;
    padding: 0.35rem 0.65rem;
  }

  .wrap {
    max-width: 52rem;
    margin: 0 auto;
    padding: 0.875rem max(0.875rem, env(safe-area-inset-right, 0px)) max(2.5rem, env(safe-area-inset-bottom, 0px)) max(0.875rem, env(safe-area-inset-left, 0px));
  }

  /* Status banner */
  .status-banner {
    min-block-size: 1.5rem;
    margin-block-end: 0.75rem;
    font-size: 0.9375rem;
    color: var(--muted);
  }
  .status-banner.ok {
    color: var(--ok);
    background: var(--ok-bg);
    border: 1px solid #35694c;
    border-radius: 8px;
    padding: 0.45rem 0.75rem;
  }
  .status-banner.bad {
    color: var(--bad);
    background: var(--bad-bg);
    border: 1px solid #8a3c42;
    border-radius: 8px;
    padding: 0.45rem 0.75rem;
  }

  /* Panels & disclosures */
  .panel {
    background: var(--panel);
    border: 1px solid var(--line);
    border-radius: 12px;
    padding: 0.875rem 1rem;
    margin-block-end: 0.875rem;
  }
  .panel-title {
    margin: 0 0 0.25rem;
    font-size: 1rem;
    font-weight: 650;
  }
  .hint {
    margin: 0 0 0.35rem;
    color: var(--muted);
    font-size: 0.84375rem;
    line-height: 1.45;
  }

  /* Hardware status & inline disclosure */
  .hw-bar {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    justify-content: space-between;
    gap: 0.5rem 0.75rem;
  }
  .hw-modes {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    gap: 0.4rem;
  }
  .mode-pill {
    display: inline-flex;
    align-items: center;
    gap: 0.3rem;
    padding: 0.25rem 0.65rem;
    border-radius: 999px;
    font-size: 0.875rem;
    border: 1px solid var(--line);
    color: var(--muted);
    background: var(--panel-alt);
  }
  .mode-pill.on {
    border-color: var(--accent);
    background: var(--accent-bg);
    color: var(--text);
    font-weight: 650;
  }

  details {
    border-top: 1px solid var(--line);
    margin-top: 0.65rem;
    padding-top: 0.65rem;
  }
  details.panel-disclosure {
    border-top: 0;
    margin-top: 0;
    padding: 0;
  }
  summary {
    list-style: none;
    display: flex;
    align-items: center;
    gap: 0.5ch;
    cursor: pointer;
    font-weight: 600;
    font-size: 0.9375rem;
    min-block-size: var(--target-size);
  }
  summary::-webkit-details-marker { display: none; }
  summary::before {
    content: "▸";
    display: inline-block;
    inline-size: 1.1em;
    flex-shrink: 0;
    color: var(--accent);
    transition: rotate 0.18s ease;
  }
  details[open] > summary::before {
    rotate: 90deg;
  }
  .summary-sub {
    margin-inline-start: auto;
    font-weight: 400;
    font-size: 0.8125rem;
    color: var(--muted);
  }
  details::details-content {
    overflow: clip;
    contain: layout;
  }
  @media (prefers-reduced-motion: no-preference) {
    details::details-content {
      interpolate-size: allow-keywords;
      transition: block-size 0.22s ease, content-visibility 0.22s ease allow-discrete;
    }
    details:not([open])::details-content {
      block-size: 0;
    }
  }

  /* Forms & inputs */
  .field {
    display: flex;
    flex-direction: column;
    align-items: stretch;
    gap: 0.25rem;
    margin-block-end: 0.875rem;
  }
  .field label {
    font-size: 0.9rem;
    font-weight: 600;
  }
  input[type="text"],
  input[type="password"],
  input[type="search"],
  input[type="number"] {
    width: 100%;
    padding: 0.55rem 0.75rem;
    border-radius: 8px;
    border: 1px solid var(--border-strong);
    background: var(--input-bg);
    color: var(--text);
  }
  :is(:user-invalid, .user-invalid-fallback),
  input[aria-invalid="true"] {
    border-color: var(--bad);
    background: #241115;
  }
  .error-msg {
    display: none;
    color: var(--bad);
    font-size: 0.84375rem;
    margin-top: 0.2rem;
  }
  :is(:user-invalid, .user-invalid-fallback) + .error-msg,
  input[aria-invalid="true"] + .error-msg,
  .error-msg.shown {
    display: block;
  }

  /* Token form */
  .token-row {
    display: flex;
    flex-wrap: wrap;
    gap: 0.5rem;
    align-items: stretch;
  }
  .token-row input {
    flex: 1 1 14rem;
  }

  /* Timing grid */
  .timing-grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(min(100%, 14rem), 1fr));
    gap: 0.75rem 1rem;
    margin-top: 0.65rem;
  }
  .timing-grid .field { margin-block-end: 0; }
  .actions {
    display: flex;
    flex-wrap: wrap;
    gap: 0.5rem;
    margin-top: 0.75rem;
    align-items: center;
  }

  /* Search & scope radio filter */
  search.filter-bar {
    display: block;
    background: var(--panel);
    border: 1px solid var(--line);
    border-radius: 12px;
    padding: 0.875rem 1rem;
    margin-block-end: 0.875rem;
  }
  .scope-fieldset {
    border: 0;
    margin: 0 0 0.75rem;
    padding: 0;
  }
  .scope-options {
    display: flex;
    flex-wrap: wrap;
    gap: 0.45rem;
  }
  .scope-option {
    display: inline-flex;
    align-items: center;
    gap: 0.4rem;
    padding: 0.4rem 0.75rem;
    border-radius: 999px;
    border: 1px solid var(--border-strong);
    background: var(--panel-alt);
    cursor: pointer;
    font-size: 0.9rem;
  }
  .scope-option:has(input:checked) {
    background: var(--accent-bg);
    border-color: var(--accent);
    font-weight: 650;
  }
  .scope-option input[type="radio"] {
    accent-color: var(--accent);
    margin: 0;
    inline-size: 1rem;
    block-size: 1rem;
  }
  .filter-summary {
    margin: 0.5rem 0 0;
    font-size: 0.84375rem;
    color: var(--muted);
  }

  /* Chord cards list + container queries */
  #list {
    container: cards / inline-size;
    display: flex;
    flex-direction: column;
    gap: 0.65rem;
  }
  .section-heading {
    margin: 0.75rem 0 0.15rem;
    padding-inline: 0.25rem;
    font-size: 0.875rem;
    font-weight: 700;
    color: var(--accent);
    letter-spacing: 0.03em;
  }
  .row {
    background: var(--panel);
    border: 1px solid var(--line);
    border-radius: 12px;
    padding: 0.875rem 1rem;
  }
  .row.editable {
    border-color: #3a4660;
  }
  .row.is-dirty {
    border-color: #a6812c;
  }
  .row-head {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    justify-content: space-between;
    gap: 0.5rem;
    margin-block-end: 0.55rem;
  }
  .row-id-group {
    display: flex;
    flex-wrap: wrap;
    align-items: baseline;
    gap: 0.45rem;
  }
  .kana-ro {
    font-size: 1.35rem;
    font-weight: 650;
  }
  .meta {
    color: var(--muted);
    font-size: 0.8125rem;
  }

  /* Compact left/right hand keycap badges */
  .hands {
    display: flex;
    flex-wrap: wrap;
    gap: 0.45rem 0.85rem;
    align-items: center;
    margin-block: 0.4rem 0.65rem;
  }
  .hand {
    display: inline-flex;
    flex-wrap: wrap;
    align-items: center;
    gap: 0.3rem;
  }
  .hand-tag {
    font-size: 0.75rem;
    color: var(--muted);
    margin-inline-end: 0.1rem;
  }
  .key {
    display: inline-flex;
    align-items: center;
    gap: 0.2rem;
    padding: 0.15rem 0.5rem;
    border-radius: 6px;
    font-size: 0.8125rem;
    font-weight: 700;
    font-family: ui-monospace, "Cascadia Code", Consolas, monospace;
  }
  .key.on-req {
    border: 1px solid var(--accent);
    background: var(--accent-bg);
    color: var(--text);
  }
  .key.on-opt {
    border: 1px dashed var(--held);
    background: var(--held-bg);
    color: var(--held);
  }
  .hand-empty {
    font-size: 0.8125rem;
    color: #6f788c;
  }

  /* Locked row output code */
  .ro-output-line {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    gap: 0.4rem;
    font-size: 0.875rem;
    color: var(--muted);
  }
  .ro-output-line code {
    padding: 0.15rem 0.45rem;
    border-radius: 6px;
    background: var(--input-bg);
    border: 1px solid var(--line);
    color: var(--text);
    font-size: 0.875rem;
  }

  /* Editable row form layout */
  .row-fields {
    display: grid;
    grid-template-columns: 1fr;
    gap: 0.75rem;
    margin-top: 0.5rem;
  }
  @container cards (inline-size > 36rem) {
    .row-fields {
      grid-template-columns: 12rem 1fr;
      align-items: start;
    }
  }
  .row-fields .field { margin-block-end: 0; }
  .kana-input {
    font-size: 1.15rem;
    font-weight: 600;
  }
  .recipe-preview {
    margin-top: 0.25rem;
    font-size: 0.8125rem;
    color: var(--muted);
  }
  .recipe-preview.warn {
    color: var(--held);
  }
  .empty-hint {
    color: var(--muted);
    font-size: 0.8125rem;
    margin-top: 0.2rem;
  }

  /* Quick insert chips */
  .chip-details {
    margin-top: 0.45rem;
    padding-top: 0.35rem;
    border-top: 1px dashed var(--line);
  }
  .chip-details > summary {
    font-size: 0.8125rem;
    font-weight: 500;
    color: var(--muted);
    min-block-size: calc(var(--target-size) * 0.85);
  }
  .chip-bar {
    display: flex;
    flex-wrap: wrap;
    gap: 0.35rem;
    margin-top: 0.4rem;
  }
  .chip-btn {
    font-size: 0.8125rem;
    padding: 0.25rem 0.55rem;
    border-radius: 6px;
    background: var(--panel-alt);
    border: 1px solid var(--border-strong);
    font-family: ui-monospace, "Cascadia Code", Consolas, monospace;
  }

  #none {
    text-align: center;
    padding: 2rem 1rem;
    color: var(--muted);
    background: var(--panel);
    border: 1px solid var(--line);
    border-radius: 12px;
  }

  /* Native modal dialog */
  dialog {
    background: var(--panel);
    color: var(--text);
    border: 1px solid var(--border-strong);
    border-radius: 14px;
    padding: 1.25rem;
    max-inline-size: min(26rem, calc(100vw - 2rem));
    box-shadow: 0 18px 48px rgb(0 0 0 / 0.55);
  }
  dialog:modal {
    overscroll-behavior: contain;
  }
  dialog::backdrop {
    background: rgb(5 7 12 / 0.72);
    overflow: hidden;
    overscroll-behavior: contain;
  }
  dialog h1 {
    margin: 0 0 0.5rem;
    font-size: 1.15rem;
  }
  dialog p {
    margin: 0 0 1rem;
    color: var(--muted);
    font-size: 0.9375rem;
  }
  .dialog-actions {
    display: flex;
    flex-wrap: wrap;
    justify-content: flex-end;
    gap: 0.5rem;
  }
</style>
</head>
<body>
<header class="top-bar">
  <div class="top-bar-inner">
    <div class="brand-group">
      <h1>Kanade</h1>
      <span id="source-badge" class="badge">載入中…</span>
      <span id="dirty-badge" class="badge dirty hidden">未儲存 0 項</span>
    </div>
    <div class="top-actions">
      <button id="token-open-btn" class="btn-ghost" type="button" aria-expanded="false">Token</button>
      <button id="reset" class="btn-danger" type="button">還原出廠</button>
      <button id="save" class="btn-primary" type="submit" form="chords-form">儲存變更</button>
    </div>
  </div>
</header>

<main class="wrap">
  <div id="status" class="status-banner" role="status" aria-live="polite">正在連線讀取設定…</div>

  <section id="token-panel" class="panel hidden" aria-labelledby="token-heading">
    <h2 id="token-heading" class="panel-title">API Token 驗證</h2>
    <form id="token-form" action="/api/chords" method="POST" novalidate>
      <div class="field">
        <label for="api-token">裝置 API Token</label>
        <span id="token-hint" class="hint">請輸入首次開機時序列埠印出的 API token，或 <code>include/secrets.h</code> 設定的 <code>WIFI_API_TOKEN</code>。</span>
        <div class="token-row">
          <input
            id="api-token"
            name="api_token"
            type="password"
            autocomplete="current-password"
            autocorrect="off"
            autocapitalize="none"
            spellcheck="false"
            enterkeyhint="done"
            aria-describedby="token-hint"
            placeholder="貼上 API token"
          >
          <button id="token-vis-btn" type="button" aria-pressed="false" aria-describedby="token-vis-warn">顯示</button>
          <button id="token-submit-btn" class="btn-primary" type="submit">驗證並讀取</button>
        </div>
        <span id="token-vis-warn" class="visually-hidden">注意：這會在畫面上明文顯示 API Token。</span>
      </div>
    </form>
  </section>

  <section class="panel" aria-labelledby="hw-heading">
    <div class="hw-bar">
      <div>
        <h2 id="hw-heading" class="panel-title">送出時機（硬體開關 GPIO21）</h2>
        <p class="hint" style="margin-bottom:0">本頁僅顯示目前開關狀態，撥動實體開關即生效。</p>
      </div>
      <div class="hw-modes">
        <span id="fire-release" class="mode-pill">全放再送</span>
        <span id="fire-first" class="mode-pill">首鍵放開就送</span>
        <button id="fire-refresh" class="btn-ghost" type="button">重新讀取</button>
      </div>
    </div>
    <details>
      <summary>GPIO21 送出時機說明</summary>
      <p class="hint" style="margin-top:0.5rem">開路為「全放再送」：全部放開並確認空檔後才送出；下一組若在前一組還沒放完就按下，會併成同一組。接地（GND）為「首鍵放開就送」：高峰後第一顆放開即送出，其餘鍵全部放開後才接下一組。</p>
    </details>
  </section>

  <section class="panel">
    <details id="timing" class="panel-disclosure">
      <summary>時間參數（進階）<span id="timing-summary" class="summary-sub">讀取中…</span></summary>
      <form id="timing-form" action="/api/timing" method="POST" novalidate>
        <p id="timing-hint" class="hint" style="margin-top:0.55rem">調整去彈跳、放開保護與長按連發毫秒數。儲存後下一輪按鍵立即套用。</p>
        <div class="timing-grid">
          <div class="field">
            <label for="timing-debounce">去彈跳（ms）</label>
            <span id="hint-debounce" class="hint">預設 8 ms · 範圍 1–49 ms</span>
            <input id="timing-debounce" name="debounce_ms" type="number" inputmode="numeric" min="1" max="49" step="1" required aria-describedby="hint-debounce" data-error="err-debounce">
            <div id="err-debounce" class="error-msg">錯誤：請輸入範圍內的整數。</div>
          </div>
          <div class="field">
            <label for="timing-release">放開保護（ms）</label>
            <span id="hint-release" class="hint">預設 10 ms · 至少為去彈跳 + 2 ms</span>
            <input id="timing-release" name="release_guard_ms" type="number" inputmode="numeric" min="3" max="500" step="1" required aria-describedby="hint-release" data-error="err-release">
            <div id="err-release" class="error-msg">錯誤：請輸入符合彈回保護下限的整數。</div>
          </div>
          <div class="field">
            <label for="timing-delay">連發延遲（ms）</label>
            <span id="hint-delay" class="hint">預設 400 ms · 範圍 51–5000 ms</span>
            <input id="timing-delay" name="repeat_delay_ms" type="number" inputmode="numeric" min="51" max="5000" step="1" required aria-describedby="hint-delay" data-error="err-delay">
            <div id="err-delay" class="error-msg">錯誤：請輸入範圍內的整數。</div>
          </div>
          <div class="field">
            <label for="timing-interval">連發間隔（ms）</label>
            <span id="hint-interval" class="hint">預設 33 ms · 範圍 25–255 ms</span>
            <input id="timing-interval" name="repeat_interval_ms" type="number" inputmode="numeric" min="25" max="255" step="1" required aria-describedby="hint-interval" data-error="err-interval">
            <div id="err-interval" class="error-msg">錯誤：請輸入範圍內的整數。</div>
          </div>
        </div>
        <div class="actions">
          <button id="timing-save" class="btn-primary" type="submit">儲存時間</button>
          <button id="timing-reset" class="btn-danger" type="button">還原時間預設</button>
          <span id="timing-status" class="hint" role="status" aria-live="polite" style="margin:0"></span>
        </div>
      </form>
    </details>
  </section>

  <search class="filter-bar" aria-label="篩選與搜尋和弦列">
    <fieldset class="scope-fieldset">
      <legend class="visually-hidden">顯示範圍</legend>
      <div class="scope-options">
        <label class="scope-option">
          <input type="radio" name="scope" value="editable" checked>
          <span id="scope-label-editable">可修改符號（14）</span>
        </label>
        <label class="scope-option">
          <input type="radio" name="scope" value="modified">
          <span id="scope-label-modified">已自訂／未儲存（0）</span>
        </label>
        <label class="scope-option">
          <input type="radio" name="scope" value="all">
          <span id="scope-label-all">全部和弦表</span>
        </label>
      </div>
    </fieldset>
    <div class="field" style="margin-block-end:0">
      <label for="q">搜尋顯示字、配方或按鍵</label>
      <input
        id="q"
        name="q"
        type="search"
        placeholder="例如：！、Shift+1、kome、LU+RT0、た 行"
        autocomplete="off"
        autocorrect="off"
        autocapitalize="none"
        spellcheck="false"
        enterkeyhint="search"
      >
    </div>
    <p id="filter-summary" class="filter-summary">只有標為可改的 14 列符號能修改顯示字與送出配方；假名列與按鍵組合固定鎖定。</p>
  </search>

  <form id="chords-form" action="/api/chords" method="POST" novalidate>
    <p id="none" class="hidden">沒有符合條件的和弦列</p>
    <div id="list"></div>
  </form>
</main>

<dialog id="confirm-dialog" aria-labelledby="confirm-title">
  <h1 id="confirm-title">確認還原？</h1>
  <p id="confirm-desc"></p>
  <form method="dialog" class="dialog-actions">
    <button value="cancel" autofocus>取消</button>
    <button id="confirm-accept" value="confirm" class="btn-danger">確認還原</button>
  </form>
</dialog>

<div id="live-announcer" class="visually-hidden" aria-live="polite"></div>

<script>
/* @generated-keys */
const KEYS = ["LL", "LU", "LR", "LD", "LT0", "LT1", "LT2", "RL", "RU", "RR", "RD", "RT0", "RT1", "RT2"];
const KANA_MAX = 47;
const TOKEN_MAX = 63;
const RECIPE_CAP = 96;
const HANDS = [["左", ["LL", "LU", "LR", "LD", "LT0", "LT1", "LT2"]], ["右", ["RL", "RU", "RR", "RD", "RT0", "RT1", "RT2"]]];
const NAMED_KEYS = ["Backspace", "Space", "Enter", "Esc", "ESC", "[ESC]", "Up", "Down", "Left", "Right", "Tab", "Hankaku", "Henkan", "Muhenkan", "Kana", "Eisuu", "Yen", "Ro", "Delete", "Insert", "Home", "End", "PageUp", "PageDown", "CapsLock", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"];
const MODIFIER_KEYS = ["Shift", "Ctrl", "Alt", "Gui"];
const FACTORY_EDITABLE = {"10": ["！", "Shift+1"], "11": ["？", "Shift+/"], "12": ["『", "z ["], "13": ["』", "z ]"], "14": ["・", "/"], "15": ["……", "z . z ."], "16": ["（", "Shift+8"], "17": ["）", "Shift+9"], "18": ["※", "kome"], "19": ["○", "maru"], "20": ["★ ☆", "hosi"], "21": ["―", "dassyu"], "22": ["", "kigou"], "23": ["→", "yajirushi"]};
const SECTIONS = [[1, ""], [8, "符號"], [26, "操作功能"], [32, "單母音"], [40, "消失又重出的Ye"], [41, "小字 單母音+半母音"], [49, "小字ゎ"], [50, "傳統 た 行"], [58, "傳統 か 行"], [66, "傳統 な 行"], [74, "傳統 さ 行"], [82, "傳統 ら 行"], [90, "傳統 ま 行"], [98, "外來語 w"], [105, "傳統 は 行"], [113, "傳統 だ 行"], [121, "傳統 が 行"], [129, "傳統 ざ 行"], [137, "傳統 ば 行"], [145, "傳統 ぱ 行"], [153, "外來語 f"], [161, "外來語 v"], [169, "外來語 kw"], [174, "外來語 gw"], [179, "外來語 sh"], [187, "外來語 j"], [195, "外來語 ch"], [200, "外來語 ts"], [205, "外來語 ti"], [210, "外來語 di"], [215, "外來語 tu"], [220, "外來語 du"]];
/* @end-generated-keys */

const QUICK_CHIPS = [
  ["Shift+", "Shift+"],
  ["Ctrl+", "Ctrl+"],
  ["Alt+", "Alt+"],
  ["Space", "Space（空白）"],
  ["Enter", "Enter"],
  ["Backspace", "Backspace"],
  ["Tab", "Tab"],
  ["Esc", "Esc"],
  ["Henkan", "変換"],
  ["Muhenkan", "無変換"],
  ["Kana", "かな"],
  ["Hankaku", "半角/全角"],
  ["Yen", "¥ (Yen)"],
  ["Ro", "ろ (Ro)"],
  ["Up", "↑"],
  ["Down", "↓"],
  ["Left", "←"],
  ["Right", "→"]
];

/* @recipe-analyzer-start */
const NAMED_SET = new Set(NAMED_KEYS);
const NAMED_LOWER = new Map(NAMED_KEYS.map((k) => [k.toLowerCase(), k]));
const MOD_SET = new Set(MODIFIER_KEYS);
const SKIP_CAP = 32;
const SKIP_TEXT = 23;

function utf8Encode(text) {
  if (typeof TextEncoder !== "undefined") return new TextEncoder().encode(text);
  const bin = unescape(encodeURIComponent(text));
  const out = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
  return out;
}

function utf8Bytes(text) {
  return utf8Encode(text).length;
}

function asciiFromBytes(bytes) {
  let s = "";
  for (let i = 0; i < bytes.length; i++) s += String.fromCharCode(bytes[i]);
  return s;
}

function isPlainAscii(b) {
  return b >= 0x21 && b <= 0x7e;
}

function analyzeRecipeBytes(bytes) {
  let events = 0;
  const skips = [];
  let overflowSkips = false;
  let failed = false;
  let skipTotal = 0;
  const parts = [];
  const caseHints = [];

  function addSkip(tokBytes, length, tooLong) {
    skipTotal += 1;
    if (skips.length >= SKIP_CAP) {
      overflowSkips = true;
      return;
    }
    const textBytes = !tooLong && tokBytes ? tokBytes.slice(0, SKIP_TEXT) : new Uint8Array(0);
    skips.push({ length, tooLong, textBytes });
  }

  function takeCombo(token) {
    let hasPlus = false;
    for (let i = 0; i < token.length; i++) {
      if (token[i] === 0x2b) { hasPlus = true; break; }
    }
    if (!hasPlus) return false;
    if (token.length === 1 && token[0] === 0x2b) return false;
    const length = token.length;
    if (length === 0 || length > TOKEN_MAX) {
      addSkip(token, length, true);
      return true;
    }
    const buf = new Uint8Array(token);
    const starts = [];
    let cursor = 0;
    while (starts.length < 6) {
      starts.push(cursor);
      let plus = -1;
      for (let i = cursor; i < buf.length; i++) {
        if (buf[i] === 0x2b) { plus = i; break; }
      }
      if (plus < 0) break;
      if (plus + 1 === buf.length) break;
      buf[plus] = 0;
      cursor = plus + 1;
    }
    function partBytes(idx) {
      const s = starts[idx];
      let e = s;
      while (e < buf.length && buf[e] !== 0) e++;
      return buf.subarray(s, e);
    }
    const n = starts.length;
    const lastB = partBytes(n - 1);
    const lastIsPlus = lastB.length === 1 && lastB[0] === 0x2b;
    let lastHasPlus = false;
    for (let i = 0; i < lastB.length; i++) {
      if (lastB[i] === 0x2b) { lastHasPlus = true; break; }
    }
    if (n < 2 || (lastHasPlus && !lastIsPlus) || n - 1 > 4) {
      addSkip(token, length, false);
      return true;
    }
    const mods = [];
    for (let i = 0; i < n - 1; i++) {
      const m = asciiFromBytes(partBytes(i));
      if (!MOD_SET.has(m)) {
        addSkip(token, length, false);
        return true;
      }
      mods.push(m);
    }
    const lastStr = asciiFromBytes(lastB);
    const singlePlain = lastB.length === 1 && isPlainAscii(lastB[0]);
    if (!singlePlain && !NAMED_SET.has(lastStr)) {
      addSkip(token, length, false);
      return true;
    }
    const presses = (n - 1) + 1;
    const room = RECIPE_CAP - events;
    if (presses + 1 > room) {
      failed = true;
      return true;
    }
    events += presses + 1;
    parts.push("複合鍵 " + mods.join("+") + "+" + lastStr);
    return true;
  }

  function takeToken(token) {
    const room = RECIPE_CAP - events;
    let allAscii = true;
    for (let i = 0; i < token.length; i++) {
      if (!isPlainAscii(token[i])) { allAscii = false; break; }
    }
    const tokStr = allAscii ? asciiFromBytes(token) : "";
    if (allAscii && NAMED_SET.has(tokStr)) {
      if (room < 2) return false;
      events += 2;
      parts.push("功能鍵 " + tokStr);
      return true;
    }
    if (takeCombo(token)) return !failed;
    const length = token.length;
    if (length > room) return false;
    if (!allAscii) {
      addSkip(token, length, false);
      return true;
    }
    events += length;
    parts.push("逐字 \"" + tokStr + "\"");
    const canon = NAMED_LOWER.get(tokStr.toLowerCase());
    if (canon && canon !== tokStr) {
      caseHints.push("「" + tokStr + "」會逐字打出字母；若要送出功能鍵請改填「" + canon + "」");
    }
    return true;
  }

  let index = 0;
  const size = bytes.length;
  while (index < size) {
    while (index < size && bytes[index] === 0x20) index++;
    if (index >= size) break;
    const start = index;
    while (index < size && bytes[index] !== 0x20) index++;
    const length = index - start;
    if (length === 0 || length > TOKEN_MAX) {
      addSkip(null, length, true);
      continue;
    }
    if (events >= RECIPE_CAP) {
      failed = true;
      events = 0;
      break;
    }
    const token = bytes.subarray(start, index);
    if (!takeToken(token)) {
      failed = true;
      events = 0;
      break;
    }
  }
  return { events, skips, overflowSkips, failed, skipTotal, parts, caseHints };
}

function analyzeRecipe(text) {
  return analyzeRecipeBytes(utf8Encode(text));
}
/* @recipe-analyzer-end */

function sectionForId(id) {
  let current = "";
  for (let i = 0; i < SECTIONS.length; i++) {
    if (id >= SECTIONS[i][0]) current = SECTIONS[i][1];
    else break;
  }
  return current || "基本／其他";
}

function factoryPair(row) {
  const pair = FACTORY_EDITABLE[String(row.id)];
  if (Array.isArray(pair)) return { kana: pair[0], output: pair[1] };
  return { kana: row.kana, output: row.output };
}

const qInput = document.getElementById("q");
const list = document.getElementById("list");
const none = document.getElementById("none");
const statusEl = document.getElementById("status");
const sourceBadge = document.getElementById("source-badge");
const dirtyBadge = document.getElementById("dirty-badge");
const tokenPanel = document.getElementById("token-panel");
const tokenOpenBtn = document.getElementById("token-open-btn");
const tokenForm = document.getElementById("token-form");
const tokenInput = document.getElementById("api-token");
const tokenVisBtn = document.getElementById("token-vis-btn");
const saveBtn = document.getElementById("save");
const resetBtn = document.getElementById("reset");
const chordsForm = document.getElementById("chords-form");
const fireReleaseEl = document.getElementById("fire-release");
const fireFirstEl = document.getElementById("fire-first");
const fireRefreshBtn = document.getElementById("fire-refresh");
const timingForm = document.getElementById("timing-form");
const timingSummaryEl = document.getElementById("timing-summary");
const timingSaveBtn = document.getElementById("timing-save");
const timingResetBtn = document.getElementById("timing-reset");
const timingStatusEl = document.getElementById("timing-status");
const confirmDialog = document.getElementById("confirm-dialog");
const confirmTitleEl = document.getElementById("confirm-title");
const confirmDescEl = document.getElementById("confirm-desc");
const confirmAcceptBtn = document.getElementById("confirm-accept");
const announcer = document.getElementById("live-announcer");

let apiToken = "";
try { apiToken = sessionStorage.getItem("jisApiToken") || ""; } catch (e) { apiToken = ""; }
tokenInput.value = apiToken;

let fireMode = "release";
let rows = [];
let savedSnapshot = new Map();
let source = "factory";
let currentScope = "editable";
let timingLimits = {
  debounce_max: 49,
  release_max: 500,
  bounce_margin_ms: 2,
  repeat_delay_min: 51,
  repeat_delay_max: 5000,
  repeat_interval_min: 25,
  repeat_interval_max: 255
};
let timingDefaults = {
  debounce_ms: 8,
  release_guard_ms: 10,
  repeat_delay_ms: 400,
  repeat_interval_ms: 33
};

// Single sequential API queue so the browser never opens concurrent sockets
// against the ESP32's single-connection non-blocking HTTP state machine.
let apiChain = Promise.resolve();
function enqueueApi(task) {
  const run = apiChain.then(task, task);
  apiChain = run.catch(() => {});
  return run;
}

let announceTimer = 0;
function announcePolite(message) {
  if (!announcer || !message) return;
  clearTimeout(announceTimer);
  announcer.textContent = "";
  announceTimer = window.setTimeout(() => {
    announcer.textContent = message;
  }, 350);
}

function linkError(input, shown) {
  const errId = input.dataset ? input.dataset.error : "";
  if (!errId) return;
  const ids = (input.getAttribute("aria-describedby") || "")
    .split(/\s+/)
    .filter((id) => id && id !== errId);
  if (shown) ids.push(errId);
  if (ids.length) input.setAttribute("aria-describedby", ids.join(" "));
  else input.removeAttribute("aria-describedby");
}

function setFieldError(input, message, reveal) {
  const errId = input.dataset ? input.dataset.error : "";
  const errNode = errId ? document.getElementById(errId) : null;
  input.setCustomValidity(message || "");
  if (message && reveal) {
    input.classList.add("user-invalid-fallback");
    input.setAttribute("aria-invalid", "true");
    if (errNode) {
      errNode.textContent = "錯誤：" + message;
      errNode.classList.add("shown");
    }
    linkError(input, true);
    announcePolite(message);
  } else if (!message) {
    input.classList.remove("user-invalid-fallback");
    input.setAttribute("aria-invalid", "false");
    if (errNode) errNode.classList.remove("shown");
    linkError(input, false);
  }
}

function el(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text != null) node.textContent = text;
  return node;
}

function setStatus(text, kind) {
  statusEl.textContent = text;
  statusEl.className = "status-banner" + (kind ? " " + kind : "");
}

function toggleTokenPanel(forceOpen) {
  const open = typeof forceOpen === "boolean" ? forceOpen : tokenPanel.classList.contains("hidden");
  tokenPanel.classList.toggle("hidden", !open);
  tokenOpenBtn.setAttribute("aria-expanded", open ? "true" : "false");
  if (open) tokenInput.focus();
}

tokenOpenBtn.addEventListener("click", () => toggleTokenPanel());

tokenVisBtn.addEventListener("click", () => {
  const shown = tokenInput.type === "text";
  tokenInput.type = shown ? "password" : "text";
  tokenVisBtn.setAttribute("aria-pressed", shown ? "false" : "true");
  tokenVisBtn.textContent = shown ? "顯示" : "隱藏";
});

let pendingConfirmResolve = null;
function askConfirm(title, description, acceptLabel) {
  confirmTitleEl.textContent = title;
  confirmDescEl.textContent = description;
  confirmAcceptBtn.textContent = acceptLabel || "確認";
  if (typeof confirmDialog.showModal === "function") {
    confirmDialog.returnValue = "";
    confirmDialog.showModal();
    return new Promise((resolve) => {
      pendingConfirmResolve = resolve;
    });
  }
  return Promise.resolve(false);
}

confirmDialog.addEventListener("close", () => {
  const choice = confirmDialog.returnValue;
  confirmDialog.returnValue = "";
  if (pendingConfirmResolve) {
    const resolve = pendingConfirmResolve;
    pendingConfirmResolve = null;
    resolve(choice === "confirm");
  }
});

function canEditLabelOutput(row) {
  return row.user_edit === "label_output";
}

function isDirtyRow(row) {
  const saved = savedSnapshot.get(row.id);
  if (!saved) return false;
  return row.kana !== saved.kana || row.output !== saved.output;
}

function isCustomRow(row) {
  if (!canEditLabelOutput(row)) return false;
  const fac = factoryPair(row);
  return row.kana !== fac.kana || row.output !== fac.output;
}

function recordSavedSnapshot() {
  savedSnapshot = new Map(rows.map((r) => [r.id, { kana: r.kana, output: r.output }]));
}

function updateBadgesAndCounts() {
  const isSaved = source === "saved";
  sourceBadge.textContent = (isSaved ? "已存檔" : "出廠表") + " · " + rows.length + " 列";
  sourceBadge.className = "badge" + (isSaved ? " saved" : "");

  let dirtyCount = 0;
  let modifiedCount = 0;
  let editableCount = 0;
  for (let i = 0; i < rows.length; i++) {
    const r = rows[i];
    if (canEditLabelOutput(r)) editableCount++;
    const dirty = isDirtyRow(r);
    const custom = isCustomRow(r);
    if (dirty) dirtyCount++;
    if (dirty || custom) modifiedCount++;
  }

  dirtyBadge.textContent = "未儲存 " + dirtyCount + " 項";
  dirtyBadge.classList.toggle("hidden", dirtyCount === 0);

  document.getElementById("scope-label-editable").textContent = "可修改符號（" + editableCount + "）";
  document.getElementById("scope-label-modified").textContent = "已自訂／未儲存（" + modifiedCount + "）";
  document.getElementById("scope-label-all").textContent = "全部和弦表（" + rows.length + "）";
}

function norm(row) {
  const required = Array.isArray(row.required) ? row.required : [];
  const optional = Array.isArray(row.optional) ? row.optional : [];
  return {
    id: row.id,
    kana: row.kana || "",
    output: row.output || "",
    repeat: row.repeat === true,
    user_edit: row.user_edit === "label_output" ? "label_output" : "no",
    required: KEYS.filter((name) => required.indexOf(name) !== -1),
    optional: KEYS.filter((name) => optional.indexOf(name) !== -1 && required.indexOf(name) === -1)
  };
}

function rowOutputProblem(row) {
  if (row.output.length > 63) return "output 太長（最多 63 字元）";
  for (let c = 0; c < row.output.length; c++) {
    const code = row.output.charCodeAt(c);
    if (code < 32 || code > 126) return "output 只能用半形英數與符號（ASCII）";
  }
  const parsed = analyzeRecipe(row.output);
  if (parsed.failed) return "配方展開超過 " + RECIPE_CAP + " 個按鍵事件，整列不會送出";
  if (parsed.skips.length > 0 || parsed.overflowSkips) {
    const names = parsed.skips
      .map((s) => (s.tooLong ? "過長項目" : asciiFromBytes(s.textBytes)))
      .filter(Boolean);
    return "含無效複合鍵或項目（" + (names.join("、") || "無法識別") + "），請檢查大小寫與 + 號";
  }
  return "";
}

function rowKanaProblem(row) {
  if (utf8Bytes(row.kana) > KANA_MAX) return "顯示字超過 " + KANA_MAX + " UTF-8 bytes";
  for (let c = 0; c < row.kana.length; c++) {
    const code = row.kana.charCodeAt(c);
    if (code < 32 || code === 127) return "顯示字含不可見控制字元";
  }
  return "";
}

function describeRecipePreview(outputText) {
  if (!outputText || outputText.trim() === "") {
    return { text: "此列留空，觸發時不送出任何按鍵。", warn: false };
  }
  const parsed = analyzeRecipe(outputText);
  if (parsed.caseHints.length > 0) {
    return { text: "提醒：" + parsed.caseHints.join("；"), warn: true };
  }
  if (parsed.parts.length > 0) {
    return { text: "解讀預覽：" + parsed.parts.join(" → "), warn: false };
  }
  return { text: "此列留空，觸發時不送出任何按鍵。", warn: false };
}

function buildHandsBadges(row) {
  const hands = el("div", "hands");
  HANDS.forEach((part) => {
    const hand = el("div", "hand");
    hand.appendChild(el("span", "hand-tag", part[0] + "手"));
    let count = 0;
    part[1].forEach((name) => {
      const isReq = row.required.indexOf(name) !== -1;
      const isOpt = row.optional.indexOf(name) !== -1;
      if (!isReq && !isOpt) return;
      count++;
      const chip = el("span", "key " + (isReq ? "on-req" : "on-opt"), isOpt ? "(" + name + ")" : name);
      chip.title = isReq ? "必按鍵" : "可選鍵（按或不按皆可）";
      hand.appendChild(chip);
    });
    if (count === 0) hand.appendChild(el("span", "hand-empty", "—"));
    hands.appendChild(hand);
  });
  return hands;
}

function syncEditableCardState(card, row) {
  const dirty = isDirtyRow(row);
  const custom = isCustomRow(row);
  card.classList.toggle("is-dirty", dirty);
  const stateSpan = card.querySelector('[data-role="row-state"]');
  if (stateSpan) {
    const tags = [];
    if (dirty) tags.push("未儲存");
    if (custom) tags.push("已自訂");
    stateSpan.textContent = tags.length ? " · " + tags.join("／") : " · 出廠值";
  }
  const restoreBtn = card.querySelector('[data-role="restore-row"]');
  if (restoreBtn) restoreBtn.disabled = !custom && !dirty;

  const emptyHint = card.querySelector(".empty-hint");
  if (emptyHint) emptyHint.hidden = row.output !== "";

  const previewEl = card.querySelector('[data-role="preview"]');
  if (previewEl) {
    const info = describeRecipePreview(row.output);
    previewEl.textContent = info.text;
    previewEl.className = "recipe-preview" + (info.warn ? " warn" : "");
  }
}

function renderEditableRow(row, index) {
  const root = el("article", "row editable");
  root.dataset.index = String(index);
  const fac = factoryPair(row);

  const head = el("div", "row-head");
  const idGroup = el("div", "row-id-group");
  idGroup.appendChild(el("strong", null, "符號 #" + row.id));
  idGroup.appendChild(el("span", "meta", sectionForId(row.id)));
  const stateSpan = el("span", "meta", "");
  stateSpan.dataset.role = "row-state";
  idGroup.appendChild(stateSpan);
  head.appendChild(idGroup);

  const restoreBtn = el("button", "btn-ghost", "還原此列");
  restoreBtn.type = "button";
  restoreBtn.dataset.role = "restore-row";
  head.appendChild(restoreBtn);
  root.appendChild(head);

  root.appendChild(buildHandsBadges(row));

  const fields = el("div", "row-fields");

  // Kana / display label field
  const kanaField = el("div", "field");
  const kanaId = "kana-" + row.id;
  const kanaHintId = "kana-hint-" + row.id;
  const kanaErrId = "kana-err-" + row.id;
  const kanaLabel = el("label", null, "顯示字");
  kanaLabel.htmlFor = kanaId;
  const kanaHint = el("span", "hint", "出廠：" + (fac.kana || "（空白）"));
  kanaHint.id = kanaHintId;
  const kana = document.createElement("input");
  kana.id = kanaId;
  kana.name = kanaId;
  kana.className = "kana-input";
  kana.type = "text";
  kana.dataset.role = "kana";
  kana.dataset.error = kanaErrId;
  kana.value = row.kana;
  kana.maxLength = KANA_MAX;
  kana.placeholder = "顯示字";
  kana.autocomplete = "off";
  kana.spellcheck = false;
  kana.setAttribute("aria-invalid", "false");
  kana.setAttribute("aria-describedby", kanaHintId);
  const kanaErr = el("div", "error-msg", "");
  kanaErr.id = kanaErrId;
  kanaField.append(kanaLabel, kanaHint, kana, kanaErr);

  // Output recipe field
  const outField = el("div", "field");
  const outId = "out-" + row.id;
  const outHintId = "out-hint-" + row.id;
  const outErrId = "out-err-" + row.id;
  const outLabel = el("label", null, "送出配方（output）");
  outLabel.htmlFor = outId;
  const outHint = el("span", "hint", "出廠：" + (fac.output || "（不送鍵）") + " · 空白分隔多鍵");
  outHint.id = outHintId;
  const output = document.createElement("input");
  output.id = outId;
  output.name = outId;
  output.className = "output";
  output.type = "text";
  output.dataset.role = "output";
  output.dataset.error = outErrId;
  output.value = row.output;
  output.maxLength = 63;
  output.placeholder = "例如 Shift+1、z [、kome";
  output.autocomplete = "off";
  output.autocorrect = "off";
  output.autocapitalize = "none";
  output.spellcheck = false;
  output.setAttribute("aria-invalid", "false");
  output.setAttribute("aria-describedby", outHintId);
  const outErr = el("div", "error-msg", "");
  outErr.id = outErrId;

  const preview = el("div", "recipe-preview", "");
  preview.dataset.role = "preview";
  const emptyHint = el("div", "empty-hint", "這列目前不送鍵");
  emptyHint.hidden = row.output !== "";

  const chipDetails = el("details", "chip-details");
  chipDetails.appendChild(el("summary", null, "常用修飾鍵／功能鍵快速插入"));
  const chipBar = el("div", "chip-bar");
  QUICK_CHIPS.forEach((pair) => {
    const cBtn = el("button", "chip-btn", pair[1]);
    cBtn.type = "button";
    cBtn.dataset.insert = pair[0];
    chipBar.appendChild(cBtn);
  });
  chipDetails.appendChild(chipBar);

  outField.append(outLabel, outHint, output, outErr, preview, emptyHint, chipDetails);
  fields.append(kanaField, outField);
  root.appendChild(fields);

  syncEditableCardState(root, row);
  return root;
}

function renderLockedRow(row, index) {
  const root = el("article", "row");
  root.dataset.index = String(index);
  const head = el("div", "row-head");
  const idGroup = el("div", "row-id-group");
  idGroup.appendChild(el("span", "kana-ro", row.kana || "（功能鍵）"));
  const metaBits = ["#" + row.id, sectionForId(row.id)];
  if (row.repeat) metaBits.push("長按連發");
  metaBits.push("鎖定");
  idGroup.appendChild(el("span", "meta", metaBits.join(" · ")));
  head.appendChild(idGroup);
  root.appendChild(head);

  root.appendChild(buildHandsBadges(row));

  const outLine = el("div", "ro-output-line");
  outLine.appendChild(el("span", null, "送出："));
  if (row.output) {
    outLine.appendChild(el("code", null, row.output));
  } else {
    outLine.appendChild(el("span", null, "（不送鍵）"));
  }
  root.appendChild(outLine);
  return root;
}

function render() {
  const frag = document.createDocumentFragment();
  let lastSec = null;
  rows.forEach((row, index) => {
    const sec = sectionForId(row.id);
    if (sec !== lastSec) {
      const h2 = el("h2", "section-heading", sec);
      h2.dataset.sectionHeader = sec;
      frag.appendChild(h2);
      lastSec = sec;
    }
    if (canEditLabelOutput(row)) frag.appendChild(renderEditableRow(row, index));
    else frag.appendChild(renderLockedRow(row, index));
  });
  list.replaceChildren(frag);
  updateBadgesAndCounts();
  applyFilter();
}

function matchesScope(row) {
  if (currentScope === "editable") return canEditLabelOutput(row);
  if (currentScope === "modified") return isDirtyRow(row) || isCustomRow(row);
  return true;
}

function applyFilter() {
  const q = qInput.value.trim().toLowerCase();
  let shown = 0;
  const visibleSections = new Set();

  Array.from(list.children).forEach((node) => {
    if (!node.classList.contains("row")) return;
    const row = rows[Number(node.dataset.index)];
    const sec = sectionForId(row.id);
    const keySpec = row.required.concat(row.optional.map((k) => "(" + k + ")")).join("+");
    const hay = [row.kana, row.output, "#" + row.id, sec, keySpec].join("\n").toLowerCase();
    const ok = matchesScope(row) && (q === "" || hay.indexOf(q) !== -1);
    node.classList.toggle("hidden", !ok);
    if (ok) {
      shown++;
      visibleSections.add(sec);
    }
  });

  Array.from(list.querySelectorAll("[data-section-header]")).forEach((hdr) => {
    const showHdr = currentScope === "all" && visibleSections.has(hdr.dataset.sectionHeader);
    hdr.classList.toggle("hidden", !showHdr);
  });

  none.classList.toggle("hidden", shown !== 0);
  const summaryEl = document.getElementById("filter-summary");
  if (summaryEl) {
    summaryEl.textContent = "目前顯示 " + shown + " 列（共 " + rows.length + " 列）。只有 14 列符號可改顯示字與 output。";
  }
}

function payload() {
  return {
    chords: rows.map((row) => ({
      id: row.id,
      required: KEYS.filter((name) => row.required.indexOf(name) !== -1),
      optional: KEYS.filter((name) => row.optional.indexOf(name) !== -1),
      kana: row.kana,
      output: row.output,
      repeat: row.repeat === true,
      user_edit: row.user_edit
    }))
  };
}

function clientError() {
  for (let i = 0; i < rows.length; i++) {
    const row = rows[i];
    for (let k = 0; k < KEYS.length; k++) {
      const name = KEYS[k];
      if (row.required.indexOf(name) !== -1 && row.optional.indexOf(name) !== -1) {
        return { index: i, role: "output", message: "第 " + (i + 1) + " 列的同一顆鍵不能又必按又可選" };
      }
    }
    const kanaErr = rowKanaProblem(row);
    if (kanaErr) return { index: i, role: "kana", message: "符號 #" + row.id + "：" + kanaErr };
    if (canEditLabelOutput(row)) {
      const outErr = rowOutputProblem(row);
      if (outErr) return { index: i, role: "output", message: "符號 #" + row.id + "：" + outErr };
    }
  }
  return null;
}

function apiFetch(url, opts) {
  const next = opts ? Object.assign({}, opts) : {};
  const headers = Object.assign({}, next.headers || {});
  if (apiToken) headers["X-Api-Token"] = apiToken;
  next.headers = headers;
  return enqueueApi(() => fetch(url, next));
}

async function readBody(res) {
  const text = await res.text();
  let data = {};
  try { data = JSON.parse(text); } catch (e) { data = {}; }
  if (res.status === 401) {
    toggleTokenPanel(true);
    const err = new Error(data.error || "請先輸入裝置 API Token");
    err.status = 401;
    throw err;
  }
  if (!res.ok || data.ok === false) throw new Error(data.error || "要求失敗（HTTP " + res.status + "）");
  return data;
}

function paintFire() {
  const isFirst = fireMode === "first";
  fireReleaseEl.classList.toggle("on", !isFirst);
  fireFirstEl.classList.toggle("on", isFirst);
  fireReleaseEl.textContent = (!isFirst ? "● " : "") + "全放再送";
  fireFirstEl.textContent = (isFirst ? "● " : "") + "首鍵放開就送";
}

async function loadFire() {
  const data = await readBody(await apiFetch("/api/fire"));
  fireMode = data.mode === "first" ? "first" : "release";
  paintFire();
}

async function load() {
  const data = await readBody(await apiFetch("/api/chords"));
  rows = (data.chords || []).map(norm);
  source = data.source === "saved" ? "saved" : "factory";
  recordSavedSnapshot();
  render();
  setStatus("已載入" + (source === "saved" ? "裝置存檔表" : "出廠預設表") + "（" + rows.length + " 列）");
}

let chordsBusy = false;
async function withBusy(fn) {
  if (chordsBusy) return;
  chordsBusy = true;
  saveBtn.disabled = true;
  resetBtn.disabled = true;
  try {
    await fn();
  } catch (err) {
    setStatus(err && err.message ? err.message : "操作失敗", "bad");
  } finally {
    chordsBusy = false;
    saveBtn.disabled = false;
    resetBtn.disabled = false;
  }
}

function validateRowInput(input, reveal) {
  if (!input || !input.dataset) return;
  const role = input.dataset.role;
  if (role !== "output" && role !== "kana") return;
  const card = input.closest(".row");
  if (!card) return;
  const row = rows[Number(card.dataset.index)];
  if (!row || !canEditLabelOutput(row)) return;
  const msg = role === "kana" ? rowKanaProblem(row) : rowOutputProblem(row);
  setFieldError(input, msg, reveal);
}

list.addEventListener("input", (ev) => {
  const input = ev.target;
  if (!input || !input.dataset) return;
  const role = input.dataset.role;
  if (role !== "output" && role !== "kana") return;
  const card = input.closest(".row");
  const row = rows[Number(card.dataset.index)];
  if (!canEditLabelOutput(row)) return;
  if (role === "output") row.output = input.value;
  else row.kana = input.value;
  validateRowInput(input, false);
  syncEditableCardState(card, row);
  updateBadgesAndCounts();
  if (currentScope === "modified") applyFilter();
});

list.addEventListener("blur", (ev) => {
  validateRowInput(ev.target, true);
}, true);

list.addEventListener("click", (ev) => {
  const btn = ev.target.closest("button");
  if (!btn) return;
  const card = btn.closest(".row");
  if (!card) return;
  const row = rows[Number(card.dataset.index)];
  if (!row || !canEditLabelOutput(row)) return;

  if (btn.dataset.role === "restore-row") {
    const fac = factoryPair(row);
    row.kana = fac.kana;
    row.output = fac.output;
    const kanaIn = card.querySelector('[data-role="kana"]');
    const outIn = card.querySelector('[data-role="output"]');
    if (kanaIn) { kanaIn.value = row.kana; setFieldError(kanaIn, "", false); }
    if (outIn) { outIn.value = row.output; setFieldError(outIn, "", false); }
    syncEditableCardState(card, row);
    updateBadgesAndCounts();
    if (currentScope === "modified") applyFilter();
    setStatus("已將符號 #" + row.id + " 回復為出廠值（請按「儲存變更」寫入裝置）");
    return;
  }

  if (btn.dataset.insert) {
    const outIn = card.querySelector('[data-role="output"]');
    if (!outIn) return;
    const ins = btn.dataset.insert;
    const start = typeof outIn.selectionStart === "number" ? outIn.selectionStart : outIn.value.length;
    const end = typeof outIn.selectionEnd === "number" ? outIn.selectionEnd : outIn.value.length;
    const before = outIn.value.slice(0, start);
    const after = outIn.value.slice(end);
    const needLeadSpace = before.length > 0 && !before.endsWith(" ") && !before.endsWith("+");
    const needTrailSpace = !ins.endsWith("+") && after.length > 0 && !after.startsWith(" ");
    const piece = (needLeadSpace ? " " : "") + ins + (needTrailSpace ? " " : "");
    if ((before + piece + after).length <= 63) {
      outIn.value = before + piece + after;
      const caret = (before + piece).length;
      outIn.focus();
      outIn.setSelectionRange(caret, caret);
      row.output = outIn.value;
      validateRowInput(outIn, false);
      syncEditableCardState(card, row);
      updateBadgesAndCounts();
    }
  }
});

document.querySelectorAll('input[name="scope"]').forEach((radio) => {
  radio.addEventListener("change", () => {
    if (radio.checked) {
      currentScope = radio.value;
      applyFilter();
    }
  });
});

qInput.addEventListener("input", () => {
  applyFilter();
});

chordsForm.addEventListener("submit", (ev) => {
  ev.preventDefault();
  withBusy(async () => {
    const problem = clientError();
    if (problem) {
      if (currentScope !== "all" && currentScope !== "editable") {
        currentScope = "editable";
        const edRadio = document.querySelector('input[name="scope"][value="editable"]');
        if (edRadio) edRadio.checked = true;
      }
      qInput.value = "";
      applyFilter();
      const card = list.querySelector('.row[data-index="' + problem.index + '"]');
      const field = card ? card.querySelector('[data-role="' + problem.role + '"]') : null;
      if (field) {
        validateRowInput(field, true);
        field.focus();
      }
      throw new Error(problem.message);
    }
    const data = await readBody(await apiFetch("/api/chords", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(payload())
    }));
    source = "saved";
    recordSavedSnapshot();
    list.querySelectorAll(".row.editable").forEach((card) => {
      syncEditableCardState(card, rows[Number(card.dataset.index)]);
    });
    updateBadgesAndCounts();
    setStatus("已儲存至裝置，下一組和弦立即套用新表（" + (data.count != null ? data.count : rows.length) + " 列）", "ok");
  });
});

resetBtn.addEventListener("click", async () => {
  const ok = await askConfirm(
    "還原成燒錄時的出廠和弦表？",
    "裝置 LittleFS 上儲存過的自訂符號與配方都會刪除，恢復成韌體內建出廠表。",
    "還原出廠表"
  );
  if (!ok) return;
  withBusy(async () => {
    const data = await readBody(await apiFetch("/api/chords/reset", { method: "POST" }));
    rows = (data.chords || []).map(norm);
    source = "factory";
    recordSavedSnapshot();
    render();
    setStatus("已還原為燒錄時的出廠和弦表", "ok");
  });
});

fireRefreshBtn.addEventListener("click", () => {
  loadFire()
    .then(() => setStatus("已更新送出時機狀態：" + (fireMode === "first" ? "首鍵放開就送" : "全放再送")))
    .catch((err) => setStatus(err && err.message ? err.message : "讀不到送出模式", "bad"));
});

async function loadAllFromDevice() {
  try {
    await load();
  } catch (err) {
    setStatus(err && err.message ? err.message : "讀不到和弦表", "bad");
    if (err && err.status === 401) return;
  }
  try {
    await loadFire();
  } catch (err) {
    setStatus(err && err.message ? err.message : "讀不到送出模式", "bad");
    if (err && err.status === 401) return;
  }
  try {
    await loadTiming();
  } catch (err) {
    setTimingStatus(err && err.message ? err.message : "讀不到時間參數", true);
  }
}

tokenForm.addEventListener("submit", (ev) => {
  ev.preventDefault();
  apiToken = tokenInput.value.trim();
  tokenInput.value = apiToken;
  try { sessionStorage.setItem("jisApiToken", apiToken); } catch (e) {}
  toggleTokenPanel(false);
  setStatus("正在使用新 Token 重新讀取…");
  loadAllFromDevice();
});

let timingBusy = false;
function setTimingStatus(text, isBad) {
  timingStatusEl.textContent = text;
  timingStatusEl.style.color = isBad ? "var(--bad)" : "var(--ok)";
}

function syncTimingHints() {
  const debRaw = Number(document.getElementById("timing-debounce").value);
  const deb = Number.isInteger(debRaw) && debRaw >= 1 ? debRaw : timingDefaults.debounce_ms;
  const minRel = deb + Number(timingLimits.bounce_margin_ms);
  const relInput = document.getElementById("timing-release");
  relInput.min = String(minRel);
  relInput.max = String(timingLimits.release_max);
  document.getElementById("timing-debounce").max = String(timingLimits.debounce_max);
  document.getElementById("timing-delay").min = String(timingLimits.repeat_delay_min);
  document.getElementById("timing-delay").max = String(timingLimits.repeat_delay_max);
  document.getElementById("timing-interval").min = String(timingLimits.repeat_interval_min);
  document.getElementById("timing-interval").max = String(timingLimits.repeat_interval_max);

  document.getElementById("hint-debounce").textContent =
    "預設 " + timingDefaults.debounce_ms + " ms · 範圍 1–" + timingLimits.debounce_max + " ms";
  document.getElementById("hint-release").textContent =
    "預設 " + timingDefaults.release_guard_ms + " ms · 範圍 " + minRel + "–" + timingLimits.release_max +
    " ms（去彈跳 + " + timingLimits.bounce_margin_ms + "）";
  document.getElementById("hint-delay").textContent =
    "預設 " + timingDefaults.repeat_delay_ms + " ms · 範圍 " + timingLimits.repeat_delay_min + "–" + timingLimits.repeat_delay_max + " ms";
  document.getElementById("hint-interval").textContent =
    "預設 " + timingDefaults.repeat_interval_ms + " ms · 範圍 " + timingLimits.repeat_interval_min + "–" + timingLimits.repeat_interval_max + " ms";
}

function validateTimingInput(input, reveal) {
  const raw = input.value.trim();
  let msg = "";
  const val = Number(raw);
  if (raw === "" || !Number.isInteger(val)) {
    msg = "請輸入整數毫秒值";
  } else if (input.id === "timing-debounce") {
    if (val < 1 || val > timingLimits.debounce_max) {
      msg = "去彈跳必須是 1 到 " + timingLimits.debounce_max;
    }
  } else if (input.id === "timing-release") {
    const debVal = Number(document.getElementById("timing-debounce").value) || 1;
    const bounce = debVal + Number(timingLimits.bounce_margin_ms);
    if (val > timingLimits.release_max) msg = "放開保護不能超過 " + timingLimits.release_max;
    else if (val < bounce) msg = "放開保護至少要 " + bounce + "（去彈跳加 " + timingLimits.bounce_margin_ms + "）";
  } else if (input.id === "timing-delay") {
    if (val < timingLimits.repeat_delay_min || val > timingLimits.repeat_delay_max) {
      msg = "連發延遲必須在 " + timingLimits.repeat_delay_min + " 到 " + timingLimits.repeat_delay_max + " 之間";
    }
  } else if (input.id === "timing-interval") {
    if (val < timingLimits.repeat_interval_min || val > timingLimits.repeat_interval_max) {
      msg = "連發間隔必須在 " + timingLimits.repeat_interval_min + " 到 " + timingLimits.repeat_interval_max + " 之間";
    }
  }
  setFieldError(input, msg, reveal);
  return msg;
}

function applyTiming(data) {
  document.getElementById("timing-debounce").value = data.debounce_ms;
  document.getElementById("timing-release").value = data.release_guard_ms;
  document.getElementById("timing-delay").value = data.repeat_delay_ms;
  document.getElementById("timing-interval").value = data.repeat_interval_ms;
  if (data.defaults) timingDefaults = data.defaults;
  if (data.limits) timingLimits = data.limits;
  syncTimingHints();
  ["timing-debounce", "timing-release", "timing-delay", "timing-interval"].forEach((id) => {
    setFieldError(document.getElementById(id), "", false);
  });
  timingSummaryEl.textContent =
    data.debounce_ms + " / " + data.release_guard_ms + " / " +
    data.repeat_delay_ms + " / " + data.repeat_interval_ms + " ms";
}

async function loadTiming() {
  const data = await readBody(await apiFetch("/api/timing"));
  applyTiming(data);
}

timingForm.addEventListener("input", (ev) => {
  const target = ev.target;
  if (!target || target.tagName !== "INPUT") return;
  if (target.id === "timing-debounce") syncTimingHints();
  validateTimingInput(target, false);
  if (target.id === "timing-debounce") {
    const rel = document.getElementById("timing-release");
    if (rel.getAttribute("aria-invalid") === "true") validateTimingInput(rel, true);
  }
});

timingForm.addEventListener("blur", (ev) => {
  if (ev.target && ev.target.tagName === "INPUT") validateTimingInput(ev.target, true);
}, true);

async function withTiming(fn) {
  if (timingBusy) return;
  timingBusy = true;
  timingSaveBtn.disabled = true;
  timingResetBtn.disabled = true;
  try {
    await fn();
  } catch (err) {
    setTimingStatus(err && err.message ? err.message : "時間設定失敗", true);
  } finally {
    timingBusy = false;
    timingSaveBtn.disabled = false;
    timingResetBtn.disabled = false;
  }
}

timingForm.addEventListener("submit", (ev) => {
  ev.preventDefault();
  const ids = ["timing-debounce", "timing-release", "timing-delay", "timing-interval"];
  for (let i = 0; i < ids.length; i++) {
    const field = document.getElementById(ids[i]);
    const problem = validateTimingInput(field, true);
    if (problem) {
      field.focus();
      setTimingStatus(problem, true);
      return;
    }
  }
  const body = {
    debounce_ms: Number(document.getElementById("timing-debounce").value.trim()),
    release_guard_ms: Number(document.getElementById("timing-release").value.trim()),
    repeat_delay_ms: Number(document.getElementById("timing-delay").value.trim()),
    repeat_interval_ms: Number(document.getElementById("timing-interval").value.trim())
  };
  withTiming(async () => {
    const data = await readBody(await apiFetch("/api/timing", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(body)
    }));
    applyTiming(data);
    setTimingStatus("已儲存時間設定，下一輪按鍵立即生效", false);
  });
});

timingResetBtn.addEventListener("click", async () => {
  const ok = await askConfirm(
    "還原時間參數為出廠預設值？",
    "儲存過的去彈跳、放開保護與連發設定都會清除，回到燒錄時的預設毫秒數。",
    "還原時間預設"
  );
  if (!ok) return;
  withTiming(async () => {
    const data = await readBody(await apiFetch("/api/timing/reset", { method: "POST" }));
    applyTiming(data);
    setTimingStatus("已回到出廠預設時間", false);
  });
});

paintFire();
loadAllFromDevice();
</script>
</body>
</html>
)HTML"
