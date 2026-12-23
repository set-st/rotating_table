#pragma once
#include <Arduino.h>

// Адмін-сторінка платформи нахилу (Wi-Fi, керування, налаштування, OTA).
// Візуально та структурно відповідає адмінці поворотного столу (web_ui.h).
// Опитування статусу — setInterval з прапорцем зайнятості (як на столі); на час OTA і
// сканування Wi-Fi пауза, бо WebServer обробляє один запит за раз.
const char PAGE_TILT[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="uk">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Платформа нахилу ESP32</title>
  <style>
    :root {
      --bg: #0d1117;
      --card-bg: rgba(22, 27, 34, 0.85);
      --border: #30363d;
      --text: #e6edf3;
      --text-muted: #8b949e;
      --primary: #58a6ff;
      --primary-hover: #388bfd;
      --success: #238636;
      --success-hover: #2ea043;
      --danger: #da3633;
      --danger-hover: #f85149;
      --warning: #d29922;
      --accent: #8957e5;
    }
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
      background: var(--bg);
      background-image: radial-gradient(circle at 50% 0%, #1f2430 0%, #0d1117 75%);
      color: var(--text);
      min-height: 100vh;
      display: flex;
      justify-content: center;
      padding: 24px 16px;
    }
    .container {
      width: 100%;
      max-width: 680px;
      display: flex;
      flex-direction: column;
      gap: 20px;
    }
    header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      flex-wrap: wrap;
      gap: 8px;
      padding-bottom: 12px;
      border-bottom: 1px solid var(--border);
    }
    header h1 {
      font-size: 1.5rem;
      font-weight: 600;
      background: linear-gradient(90deg, #58a6ff, #bc8cff);
      -webkit-background-clip: text;
      -webkit-text-fill-color: transparent;
    }
    .badge-group { display: flex; gap: 6px; flex-wrap: wrap; align-items: center; }
    .badge {
      padding: 4px 12px;
      border-radius: 20px;
      font-size: 0.75rem;
      font-weight: 600;
      text-transform: uppercase;
      letter-spacing: 0.5px;
    }
    .badge-idle { background: #23863633; color: #3fb950; border: 1px solid #238636; }
    .badge-moving { background: #1f6feb33; color: #58a6ff; border: 1px solid #1f6feb; animation: pulse 1.5s infinite; }
    .badge-homing { background: #d2992233; color: #e3b341; border: 1px solid #d29922; animation: pulse 1.5s infinite; }
    .badge-holding { background: #a371f733; color: #d2a8ff; border: 1px solid #8957e5; animation: pulse 1.5s infinite; }
    .badge-connected { background: #23863633; color: #3fb950; border: 1px solid #238636; }
    .badge-disconnected { background: #da363333; color: #f85149; border: 1px solid #da3633; }
    .badge-warning { background: #d2992233; color: #e3b341; border: 1px solid #9e6a03; }
    .badge-neutral { background: #21262d; color: var(--text-muted); border: 1px solid var(--border); }
    .badge-stopped, .badge-error { background: #da363333; color: #f85149; border: 1px solid #da3633; }
    @keyframes pulse {
      0%, 100% { opacity: 1; }
      50% { opacity: 0.6; }
    }
    .card {
      background: var(--card-bg);
      border: 1px solid var(--border);
      border-radius: 12px;
      padding: 20px;
      box-shadow: 0 8px 24px rgba(0,0,0,0.4);
      backdrop-filter: blur(10px);
    }
    .card-title {
      font-size: 1rem;
      font-weight: 600;
      margin-bottom: 16px;
      color: var(--text-muted);
      text-transform: uppercase;
      letter-spacing: 0.5px;
      display: flex;
      align-items: center;
      justify-content: space-between;
      flex-wrap: wrap;
      gap: 8px;
    }
    details.card summary {
      cursor: pointer;
      list-style: none;
      user-select: none;
      margin-bottom: 0;
    }
    details.card summary::-webkit-details-marker { display: none; }
    details.card[open] summary {
      margin-bottom: 16px;
      padding-bottom: 10px;
      border-bottom: 1px solid rgba(48, 54, 61, 0.5);
    }
    .summary-arrow {
      font-size: 0.9rem;
      color: var(--text-muted);
      transition: transform 0.2s ease;
      margin-left: 8px;
    }
    details.card[open] .summary-arrow { transform: rotate(180deg); }
    .status-grid {
      display: grid;
      grid-template-columns: repeat(2, 1fr);
      gap: 16px;
    }
    .status-item {
      background: rgba(13, 17, 23, 0.6);
      padding: 14px;
      border-radius: 8px;
      border: 1px solid rgba(48, 54, 61, 0.5);
    }
    .status-item .label {
      font-size: 0.8rem;
      color: var(--text-muted);
      margin-bottom: 4px;
    }
    .status-item .value {
      font-size: 1.6rem;
      font-weight: 700;
      color: var(--text);
    }
    .status-item .sub {
      font-size: 0.75rem;
      color: var(--text-muted);
      margin-top: 2px;
    }
    .btn-row {
      display: flex;
      gap: 10px;
      margin-top: 14px;
      flex-wrap: wrap;
    }
    button {
      background: var(--primary);
      color: #fff;
      border: none;
      border-radius: 6px;
      padding: 10px 18px;
      font-size: 0.9rem;
      font-weight: 600;
      cursor: pointer;
      transition: all 0.2s;
      display: inline-flex;
      align-items: center;
      justify-content: center;
      gap: 8px;
    }
    button:hover { background: var(--primary-hover); transform: translateY(-1px); }
    button:active { transform: translateY(0); }
    button.btn-success { background: var(--success); }
    button.btn-success:hover { background: var(--success-hover); }
    button.btn-danger { background: var(--danger); }
    button.btn-danger:hover { background: var(--danger-hover); }
    button.btn-secondary { background: #21262d; border: 1px solid var(--border); color: var(--text); }
    button.btn-secondary:hover { background: #30363d; }
    button:disabled { opacity: 0.4; cursor: not-allowed; transform: none; }
    .form-group {
      margin-bottom: 14px;
    }
    .form-group label {
      display: block;
      font-size: 0.85rem;
      color: var(--text-muted);
      margin-bottom: 6px;
    }
    .form-group label.check {
      display: flex;
      align-items: center;
      gap: 8px;
      color: var(--text);
      margin-top: 22px;
    }
    .form-group input[type="checkbox"] { width: 16px; height: 16px; accent-color: var(--primary); }
    .grid-2 {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 12px;
    }
    .input-row {
      display: flex;
      gap: 10px;
      align-items: center;
    }
    input[type="number"], input[type="text"], input[type="password"], select {
      background: #0d1117;
      border: 1px solid var(--border);
      border-radius: 6px;
      color: var(--text);
      padding: 10px 14px;
      font-size: 1rem;
      width: 100%;
    }
    input:focus, select:focus {
      outline: none;
      border-color: var(--primary);
      box-shadow: 0 0 0 2px rgba(88, 166, 255, 0.2);
    }
    .input-with-btn {
      position: relative;
      display: flex;
      align-items: center;
    }
    .input-with-btn input { padding-right: 44px; }
    .input-with-btn .btn-inside {
      position: absolute;
      right: 6px;
      background: transparent;
      border: none;
      color: var(--text-muted);
      padding: 6px;
      font-size: 1rem;
      cursor: pointer;
    }
    .input-with-btn .btn-inside:hover { color: var(--text); transform: none; }
    .presets {
      display: flex;
      gap: 6px;
      flex-wrap: wrap;
      margin-top: 8px;
    }
    .presets button { padding: 6px 10px; font-size: 0.8rem; }
    .toggle-group {
      display: flex;
      background: #0d1117;
      border: 1px solid var(--border);
      border-radius: 6px;
      overflow: hidden;
      margin-bottom: 14px;
    }
    .toggle-btn {
      flex: 1;
      padding: 8px;
      text-align: center;
      font-size: 0.85rem;
      font-weight: 500;
      color: var(--text-muted);
      cursor: pointer;
      transition: all 0.2s;
    }
    .toggle-btn.active {
      background: #21262d;
      color: var(--primary);
      font-weight: 600;
    }
    .indicator-dot {
      display: inline-block;
      width: 8px;
      height: 8px;
      border-radius: 50%;
      margin-right: 6px;
    }
    .dot-on { background: #3fb950; box-shadow: 0 0 6px #3fb950; }
    .dot-off { background: #8b949e; }
    .info-box {
      background: rgba(13, 17, 23, 0.6);
      padding: 12px 14px;
      border-radius: 8px;
      border: 1px solid rgba(48, 54, 61, 0.5);
      margin-bottom: 14px;
      font-size: 0.85rem;
      display: flex;
      flex-direction: column;
      gap: 4px;
    }
    .info-box .val { color: var(--text); }
    .info-box .hl { color: #79c0ff; font-family: monospace; }
    .section-title {
      font-size: 0.9rem;
      color: var(--text);
      margin-bottom: 8px;
      font-weight: 600;
      border-bottom: 1px solid rgba(48, 54, 61, 0.3);
      padding-bottom: 4px;
    }
    .hint {
      font-size: 0.85rem;
      color: var(--text-muted);
      margin-bottom: 12px;
    }
    .hint-small {
      font-size: 0.8rem;
      color: var(--text-muted);
      margin-top: 12px;
    }
    .err-text {
      color: var(--danger);
      font-size: 0.8rem;
      min-height: 1em;
    }
    .net-list {
      display: flex;
      flex-wrap: wrap;
      gap: 6px;
      margin-bottom: 12px;
    }
    .net-list button { padding: 4px 8px; font-size: 0.8rem; }
    #toast {
      position: fixed;
      bottom: 20px;
      right: 20px;
      padding: 12px 20px;
      border-radius: 8px;
      background: #21262d;
      border: 1px solid var(--border);
      color: var(--text);
      font-size: 0.9rem;
      display: none;
      box-shadow: 0 8px 24px rgba(0,0,0,0.6);
      z-index: 1000;
      max-width: 90vw;
    }
    @media (max-width: 520px) {
      .status-grid, .grid-2 { grid-template-columns: 1fr; }
      header h1 { font-size: 1.2rem; }
    }
  </style>
</head>
<body>
  <div class="container">
    <header>
      <h1>Платформа нахилу ESP32</h1>
      <div class="badge-group">
        <span id="badgeState" class="badge badge-idle">—</span>
        <span id="badgeFw" class="badge badge-neutral">fw —</span>
      </div>
    </header>

    <!-- КАРТКА ПОТОЧНОГО СТАНУ ПЛАТФОРМИ (LIVE ПО WI-FI) -->
    <div class="card">
      <div class="card-title">
        <span>Платформа (Live)</span>
        <div class="badge-group">
          <span id="badgeGyro" class="badge badge-disconnected">GYRO OFFLINE</span>
          <span id="badgeWifi" class="badge badge-neutral">—</span>
        </div>
      </div>
      <div class="status-grid">
        <div class="status-item">
          <div class="label">Кут (гіроскоп)</div>
          <div class="value"><span id="valAngle">—</span>°</div>
          <div class="sub">Ціль: <span id="valTarget">—</span>°</div>
        </div>
        <div class="status-item">
          <div class="label">Кут двигуна</div>
          <div class="value"><span id="valMotorAngle">—</span>°</div>
          <div class="sub">Швидкість: <span id="valSpeed">—</span> °/с</div>
        </div>
        <div class="status-item">
          <div class="label">Pitch</div>
          <div class="value"><span id="valPitch">—</span>°</div>
          <div class="sub">Уперед / назад</div>
        </div>
        <div class="status-item">
          <div class="label">Roll</div>
          <div class="value"><span id="valRoll">—</span>°</div>
          <div class="sub">Ліворуч / праворуч</div>
        </div>
      </div>
      <div class="info-box" style="margin-top: 12px; margin-bottom: 0;">
        <div>
          <span class="indicator-dot dot-off" id="dotHomed"></span>Пошук виконано:
          <span class="val" id="txtHomed">—</span>
        </div>
        <div>
          <span class="indicator-dot dot-off" id="dotEndstop"></span>Кінцевик крайньої точки:
          <span class="val" id="txtEndstop">—</span>
        </div>
        <div id="holdRow" style="display:none;">
          <span class="indicator-dot dot-off" id="dotHold"></span>Утримання кута:
          <span class="val" id="txtHold">—</span>
        </div>
        <div>Нуль гіроскопа: <span class="val" id="txtGyroZero">—</span></div>
        <div>IP / RSSI: <span class="hl" id="txtIpRssi">—</span></div>
      </div>
      <div id="errLine" class="err-text" style="margin-top: 8px;"></div>
    </div>

    <!-- КАРТКА КЕРУВАННЯ ПЛАТФОРМОЮ -->
    <details class="card" id="detailsControl" open>
      <summary class="card-title">
        <span>Керування платформою</span>
        <span class="summary-arrow">▼</span>
      </summary>

      <div class="toggle-group">
        <div id="btnModeAbs" class="toggle-btn active" onclick="setRelativeMode(false)">Абсолютний кут</div>
        <div id="btnModeRel" class="toggle-btn" onclick="setRelativeMode(true)">Відносний кут (Δ)</div>
      </div>

      <div class="grid-2">
        <div class="form-group">
          <label for="inputAngle">Кут нахилу (градуси):</label>
          <div class="input-row">
            <input type="number" id="inputAngle" value="0" step="0.1">
            <span style="font-size:1.1rem; color:var(--text-muted)">°</span>
          </div>
        </div>
        <div class="form-group">
          <label for="inputSpeed">Швидкість (°/с):</label>
          <input type="number" id="inputSpeed" value="0" step="0.5">
        </div>
      </div>

      <div class="btn-row">
        <button id="btnMove" style="flex: 1;" onclick="sendMove()">Нахилити платформу</button>
      </div>

      <div class="section-title" style="margin-top: 20px;">Положення та безпека</div>
      <div class="btn-row" style="margin-top: 0;">
        <button class="btn-success" onclick="sendCmd({cmd:'home'}, 'Пошук крайньої точки')">Знайти кінцевик (Home)</button>
        <button class="btn-secondary" onclick="sendCmd({cmd:'zero'}, 'Поточна позиція = 0°')">Скинути кут в 0°</button>
        <button class="btn-secondary" onclick="sendCmd({cmd:'home_here'}, 'Поточний кут запам\'ятано як ціль після homing')">Запам'ятати поточний кут як ціль після homing</button>
        <button class="btn-danger" onclick="sendCmd({cmd:'stop'}, 'СТОП')">СТОП</button>
      </div>

      <div class="section-title" id="holdTitle" style="margin-top: 20px; display:none;">Утримання кута</div>
      <div class="grid-2" id="holdGrid" style="display:none;">
        <div class="form-group">
          <label for="holdTarget">Утримувати на куті, °:</label>
          <input type="number" id="holdTarget" value="0" step="0.1">
        </div>
        <div class="form-group" style="display:flex; align-items:flex-end;">
          <div class="btn-row" style="margin-top:0; width:100%;">
            <button class="btn-success" style="flex:1;" onclick="sendCmd({cmd:'hold',enabled:true,target:num('holdTarget')}, 'Утримання увімкнено')">Утримувати</button>
            <button class="btn-secondary" style="flex:1;" onclick="sendCmd({cmd:'hold',enabled:false}, 'Утримання вимкнено')">Вимкнути</button>
          </div>
        </div>
      </div>

      <div class="section-title" style="margin-top: 20px;">Гіроскоп GY-521</div>
      <p class="hint">Виставте платформу по бульбашковому рівню, потім зафіксуйте горизонт. Для калібрування тримайте платформу нерухомо.</p>
      <div class="btn-row" style="margin-top: 0;">
        <button class="btn-secondary" onclick="sendCmd({cmd:'gyro_zero'}, 'Нуль гіроскопа збережено')">Поточний нахил = горизонт (нуль)</button>
        <button class="btn-secondary" onclick="if(confirm('Тримайте платформу нерухомо. Калібрувати?'))sendCmd({cmd:'gyro_cal'}, 'Калібрування гіроскопа')">Калібрування гіроскопа</button>
      </div>
    </details>

    <!-- КАРТКА НАЛАШТУВАНЬ -->
    <details class="card" id="detailsSettings">
      <summary class="card-title">
        <span>Налаштування</span>
        <span class="summary-arrow">▼</span>
      </summary>
      <form id="settingsForm" onsubmit="saveSettings(event)">
        <div id="settingsGrid" class="grid-2"></div>
        <div class="btn-row">
          <button type="submit" class="btn-success">Зберегти</button>
          <button type="button" class="btn-secondary" onclick="loadSettings()">Перечитати</button>
        </div>
      </form>
    </details>

    <!-- КАРТКА WI-FI -->
    <details class="card" id="detailsWifi">
      <summary class="card-title">
        <span>Wi-Fi</span>
        <span class="summary-arrow">▼</span>
      </summary>

      <div class="info-box">
        <div><strong>Режим:</strong> <span class="val" id="wifiMode">—</span></div>
        <div><strong>Поточна мережа:</strong> <span class="val" id="wifiCurrent">—</span></div>
        <div><strong>IP-адреса:</strong> <span class="hl" id="wifiIp">—</span></div>
      </div>

      <div class="btn-row" style="margin-top: 0; margin-bottom: 10px;">
        <button class="btn-secondary" onclick="scanWifi()">Сканувати мережі</button>
      </div>
      <div id="nets" class="net-list"></div>

      <div class="grid-2">
        <div class="form-group">
          <label for="staSsid">Назва мережі роутера (SSID):</label>
          <input type="text" id="staSsid">
        </div>
        <div class="form-group">
          <label for="staPass">Пароль від Wi-Fi мережі:</label>
          <div class="input-with-btn">
            <input type="password" id="staPass" placeholder="Пароль до роутера (якщо є)">
            <button type="button" class="btn-inside" onclick="togglePassVisibility('staPass')" title="Показати/приховати">👁</button>
          </div>
        </div>
      </div>

      <div style="border-top: 1px solid var(--border); padding-top: 16px; margin-top: 6px;">
        <div class="section-title">Власна точка доступу (SoftAP)</div>
        <p class="hint">Плата активує цю мережу за відсутності зв'язку з роутером.</p>
        <div class="grid-2">
          <div class="form-group">
            <label for="apSsid">Ім'я точки (AP SSID):</label>
            <input type="text" id="apSsid" placeholder="TiltPlatform-ESP32">
          </div>
          <div class="form-group">
            <label for="apPass">Пароль точки (AP Password):</label>
            <div class="input-with-btn">
              <input type="password" id="apPass" placeholder="Мінімум 8 символів (або порожньо)">
              <button type="button" class="btn-inside" onclick="togglePassVisibility('apPass')" title="Показати/приховати">👁</button>
            </div>
          </div>
        </div>
      </div>

      <div class="btn-row">
        <button class="btn-success" style="flex: 1;" onclick="saveWifi()">Зберегти та перезавантажити</button>
        <button class="btn-secondary" onclick="resetWifi()">Скинути до заводських</button>
      </div>
    </details>

    <!-- КАРТКА OTA -->
    <details class="card" id="detailsOta">
      <summary class="card-title">
        <span>Оновлення прошивки (OTA)</span>
        <span class="summary-arrow">▼</span>
      </summary>
      <p class="hint">
        Буде використано BIN-файл tilt_platform.bin з останнього релізу репозиторію
        set-st/rotating_table. Не вимикайте живлення під час оновлення.
      </p>
      <div id="txtOta" class="info-box">
        Натисніть «Перевірити реліз», щоб дізнатися про оновлення.
      </div>
      <div class="btn-row">
        <button class="btn-secondary" onclick="checkOta()">Перевірити реліз</button>
        <button class="btn-success" onclick="updateOta()">Оновити прошивку</button>
      </div>
    </details>
  </div>

  <div id="toast"></div>

  <script>
    const FIELDS = [
      ['pin_step','Пін STEP','i'], ['pin_dir','Пін DIR','i'], ['pin_enable','Пін ENA (-1 без ENA)','i'],
      ['step_active_low','STEP: активний LOW','b'], ['dir_positive_high','DIR: HIGH = плюс','b'], ['enable_active_high','ENA: активний HIGH','b'],
      ['pin_endstop','Пін кінцевика','i'], ['endstop_inverted','Кінцевик інвертований','b'], ['endstop_debounce_ms','Дебаунс, мс','i'],
      ['pin_sda','Пін SDA','i'], ['pin_scl','Пін SCL','i'], ['mpu_addr','Адреса MPU (десятк.)','i'], ['tilt_axis','Вісь (0 Pitch, 1 Roll)','i'],
      ['steps_per_rev','Кроків на оберт','f'], ['microsteps','Мікрокрок','f'], ['gear_ratio','Передавальне число','f'],
      ['def_speed','Швидкість за замовч., °/с','f'], ['max_speed','Макс. швидкість, °/с','f'], ['accel','Прискорення, °/с²','f'],
      ['min_angle','Мін. кут, °','f'], ['max_angle','Макс. кут, °','f'],
      ['homing_dir','Напрям homing (-1 / 1)','i'], ['homing_fast_speed','Homing швидко, °/с','f'], ['homing_slow_speed','Homing повільно, °/с','f'],
      ['homing_backoff_deg','Відкат від кінцевика, °','f'], ['auto_home','Автопошук при старті','b'], ['home_target_angle','Кут після homing, °','f'], ['home_to_target','Йти в кут після homing (без гіроскопа)','b'],

    ];

    let paused = false;
    let isRelative = false;
    let isStatusUpdating = false;

    function num(id) { return parseFloat(document.getElementById(id).value) || 0; }

    function toast(msg, duration = 3000) {
      const t = document.getElementById('toast');
      t.innerHTML = msg;
      t.style.display = 'block';
      if (duration > 0) {
        setTimeout(() => { t.style.display = 'none'; }, duration);
      }
    }

    function setRelativeMode(rel) {
      isRelative = rel;
      document.getElementById('btnModeAbs').classList.toggle('active', !rel);
      document.getElementById('btnModeRel').classList.toggle('active', rel);
    }

    function togglePassVisibility(id) {
      const input = document.getElementById(id);
      input.type = (input.type === 'password') ? 'text' : 'password';
    }

    function setDot(id, on) {
      document.getElementById(id).className = 'indicator-dot ' + (on ? 'dot-on' : 'dot-off');
    }

    async function api(path, opts) {
      const ctl = new AbortController();
      const t = setTimeout(() => ctl.abort(), 15000);
      try {
        const r = await fetch(path, Object.assign({ signal: ctl.signal }, opts || {}));
        const j = await r.json().catch(() => ({}));
        return { ok: r.ok, status: r.status, data: j };
      } catch (e) {
        return { ok: false, status: 0, data: { error: 'Немає зв\'язку з платформою' } };
      } finally { clearTimeout(t); }
    }
    function postJson(path, body) {
      return api(path, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body || {}) });
    }

    function renderStatus(s) {
      const st = document.getElementById('badgeState');
      let cls = 'badge-idle';
      if (s.state === 'ERROR' || s.state === 'STOPPED') cls = 'badge-error';
      else if (s.state === 'HOMING') cls = 'badge-homing';
      else if (s.hold) cls = 'badge-holding';
      else if (s.state !== 'IDLE') cls = 'badge-moving';
      st.textContent = s.state;
      st.className = 'badge ' + cls;

      document.getElementById('badgeFw').textContent = 'fw ' + (s.fw || '—');

      const gyro = document.getElementById('badgeGyro');
      gyro.textContent = s.gyro_ok ? 'GYRO OK' : 'GYRO OFFLINE';
      gyro.className = 'badge ' + (s.gyro_ok ? 'badge-connected' : 'badge-disconnected');

      const wifi = document.getElementById('badgeWifi');
      wifi.textContent = s.wifi_mode || '—';
      wifi.className = 'badge ' + (s.wifi_mode === 'STA' ? 'badge-connected' : 'badge-warning');

      document.getElementById('valAngle').textContent = Number(s.angle).toFixed(2);
      document.getElementById('valMotorAngle').textContent = Number(s.motor_angle).toFixed(2);
      document.getElementById('valTarget').textContent = Number(s.target).toFixed(2);
      document.getElementById('valSpeed').textContent = Number(s.speed).toFixed(2);
      document.getElementById('valPitch').textContent = Number(s.pitch).toFixed(1);
      document.getElementById('valRoll').textContent = Number(s.roll).toFixed(1);

      document.getElementById('txtHomed').textContent = s.homed ? 'так' : 'ні';
      setDot('dotHomed', !!s.homed);
      document.getElementById('txtEndstop').textContent = s.endstop ? 'натиснуто' : 'вільно';
      setDot('dotEndstop', !!s.endstop);
      document.getElementById('txtHold').textContent = s.hold ? 'увімкнено' : 'вимкнено';
      // Удержание показуємо лише якщо прошивка його підтримує (зараз вимкнено)
      const holdOn = s.hold_supported === true ? '' : 'none';
      ['holdRow', 'holdTitle', 'holdGrid'].forEach(id => document.getElementById(id).style.display = holdOn);
      setDot('dotHold', !!s.hold);
      document.getElementById('txtGyroZero').textContent = s.gyro_zero_set ? 'збережено' : 'не задано';
      document.getElementById('txtIpRssi').textContent = (s.ip || '—') + ' / ' + (s.rssi || 0) + ' dBm';

      document.getElementById('errLine').textContent = s.err ? 'Помилка: ' + s.err : '';
    }

    async function refreshStatus() {
      if (paused || isStatusUpdating) return;
      isStatusUpdating = true;
      try {
        const r = await api('/api/status');
        if (r.ok && r.data.status === 'ok') renderStatus(r.data);
        else document.getElementById('errLine').textContent = r.data.error || 'Немає відповіді від платформи';
      } finally {
        isStatusUpdating = false;
      }
    }

    async function sendCmd(body, label) {
      const r = await postJson('/api/cmd', body);
      if (r.ok) toast(label ? label + ': виконано' : 'Команду виконано: ' + body.cmd);
      else toast('Помилка: ' + (r.data.error || 'немає відповіді'));
      refreshStatus();
    }

    function sendMove() {
      const angle = num('inputAngle');
      const speed = num('inputSpeed');
      sendCmd({ cmd: 'move', angle: angle, speed: speed, relative: isRelative }, 'Нахил на ' + angle + '°');
    }

    function buildSettingsForm() {
      const grid = document.getElementById('settingsGrid');
      grid.innerHTML = '';
      for (const [key, label, type] of FIELDS) {
        const wrap = document.createElement('div');
        wrap.className = 'form-group';
        const input = document.createElement('input');
        input.id = 'f_' + key;
        if (type === 'b') {
          const lbl = document.createElement('label');
          lbl.className = 'check';
          input.type = 'checkbox';
          lbl.appendChild(input);
          lbl.appendChild(document.createTextNode(label));
          wrap.appendChild(lbl);
        } else {
          const lbl = document.createElement('label');
          lbl.htmlFor = input.id;
          lbl.textContent = label;
          input.type = 'number';
          input.step = type === 'i' ? '1' : 'any';
          wrap.appendChild(lbl);
          wrap.appendChild(input);
        }
        grid.appendChild(wrap);
      }
    }

    async function loadSettings() {
      const r = await api('/api/settings');
      if (!r.ok) { toast('Помилка: ' + (r.data.error || 'Не вдалося прочитати налаштування')); return; }
      for (const [key, , type] of FIELDS) {
        const el = document.getElementById('f_' + key);
        if (!el || r.data[key] === undefined) continue;
        if (type === 'b') el.checked = !!r.data[key]; else el.value = r.data[key];
      }
      toast('Налаштування завантажено');
    }

    async function saveSettings(ev) {
      ev.preventDefault();
      const body = {};
      for (const [key, , type] of FIELDS) {
        const el = document.getElementById('f_' + key);
        if (!el) continue;
        if (type === 'b') { body[key] = el.checked; continue; }
        const v = type === 'i' ? parseInt(el.value, 10) : parseFloat(el.value);
        if (!isNaN(v)) body[key] = v;
      }
      toast('Надсилання налаштувань...');
      const r = await postJson('/api/settings', body);
      if (r.ok && r.data.status === 'ok') {
        if (r.data.reboot) {
          toast('Збережено. Змінено пін або режим: платформа перезавантажується, зачекайте ~5 с.', 6000);
          paused = true; setTimeout(() => { paused = false; }, 6000);
        } else toast('Налаштування збережено');
      } else toast('Помилка: ' + (r.data.error || 'Помилка збереження'));
    }

    async function loadWifi() {
      const r = await api('/api/wifi/config');
      if (!r.ok) return;
      document.getElementById('staSsid').value = r.data.sta_ssid || '';
      document.getElementById('apSsid').value = r.data.ap_ssid || '';
      document.getElementById('wifiMode').textContent = r.data.mode || '—';
      document.getElementById('wifiCurrent').textContent = r.data.connected ? (r.data.current_ssid || '—') : 'немає зв\'язку з роутером';
      document.getElementById('wifiIp').textContent = r.data.ip || '—';
    }

    async function scanWifi() {
      paused = true;
      toast('Сканування мереж...', 0);
      const r = await api('/api/wifi/scan');
      paused = false;
      const box = document.getElementById('nets');
      box.innerHTML = '';
      if (!r.ok) { toast('Помилка: ' + (r.data.error || 'Сканування не вдалося')); return; }
      for (const n of (r.data.networks || [])) {
        const b = document.createElement('button');
        b.className = 'btn-secondary';
        b.textContent = (n.ssid || '(прихована)') + ' ' + n.rssi + ' dBm' + (n.secure ? '' : ' (відкрита)');
        b.onclick = () => { document.getElementById('staSsid').value = n.ssid; };
        box.appendChild(b);
      }
      toast('Знайдено мереж: ' + ((r.data.networks || []).length));
    }

    async function saveWifi() {
      const body = {
        sta_ssid: document.getElementById('staSsid').value,
        sta_pass: document.getElementById('staPass').value,
        ap_ssid: document.getElementById('apSsid').value,
        ap_pass: document.getElementById('apPass').value
      };
      if (!confirm('Зберегти Wi-Fi і перезавантажити платформу?')) return;
      const r = await postJson('/api/wifi/save', body);
      toast(r.data.message || ('Помилка: ' + (r.data.error || '')), 6000);
      if (r.ok) paused = true;
    }

    async function resetWifi() {
      if (!confirm('Скинути Wi-Fi до вихідних значень і перезавантажити?')) return;
      const r = await postJson('/api/wifi/reset', {});
      toast(r.data.message || ('Помилка: ' + (r.data.error || '')), 6000);
      if (r.ok) paused = true;
    }

    async function checkOta() {
      paused = true;
      const out = document.getElementById('txtOta');
      out.textContent = 'Перевірка GitHub...';
      const r = await api('/api/ota/latest');
      paused = false;
      if (r.ok) out.textContent = 'Доступна версія ' + r.data.tag + ' (поточна ' + r.data.current_version + ', ' + r.data.size + ' байт)';
      else out.textContent = 'Помилка: ' + (r.data.error || 'Не вдалося перевірити оновлення');
    }

    async function updateOta() {
      if (!confirm('Оновити прошивку з GitHub? Платформа перезавантажиться.')) return;
      paused = true;
      document.getElementById('txtOta').textContent = 'Завантаження та запис прошивки... не вимикайте живлення';
      const r = await postJson('/api/ota/update', {});
      if (r.ok) {
        document.getElementById('txtOta').textContent = r.data.message;
      } else {
        document.getElementById('txtOta').textContent = 'Помилка: ' + (r.data.error || 'Оновлення не вдалося');
        paused = false;
      }
    }

    buildSettingsForm();
    loadSettings();
    loadWifi();
    refreshStatus();
    setInterval(refreshStatus, 500);
  </script>
</body>
</html>
)rawliteral";
