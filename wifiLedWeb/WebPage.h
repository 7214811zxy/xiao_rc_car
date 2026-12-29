#pragma once

#include <Arduino.h>

const char WEB_PAGE_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>XIAO LED Control</title>
  <style>
    :root {
      color-scheme: light dark;
      font-family: Arial, sans-serif;
      line-height: 1.4;
    }

    body {
      margin: 0;
      padding: 24px;
      background: #f5f7fb;
      color: #17202a;
    }

    main {
      max-width: 720px;
      margin: 0 auto;
    }

    h1 {
      margin: 0 0 16px;
      font-size: 28px;
    }

    .controls {
      display: flex;
      gap: 10px;
      flex-wrap: wrap;
      margin: 18px 0;
    }

    button {
      min-width: 92px;
      min-height: 44px;
      border: 0;
      border-radius: 6px;
      background: #185abc;
      color: white;
      font-size: 16px;
      cursor: pointer;
    }

    button.secondary {
      background: #4f5b66;
    }

    .status {
      display: grid;
      grid-template-columns: repeat(auto-fit, minmax(180px, 1fr));
      gap: 10px;
    }

    .item {
      border: 1px solid #d6dde8;
      border-radius: 6px;
      padding: 12px;
      background: white;
    }

    .label {
      color: #5f6f80;
      font-size: 13px;
    }

    .value {
      margin-top: 4px;
      font-size: 20px;
      font-weight: 700;
      overflow-wrap: anywhere;
    }

    @media (prefers-color-scheme: dark) {
      body {
        background: #111820;
        color: #edf2f7;
      }

      .item {
        background: #182331;
        border-color: #2c3a4a;
      }

      .label {
        color: #a9b8c8;
      }
    }
  </style>
</head>
<body>
  <main>
    <h1>XIAO ESP32S3 LED Control</h1>
    <div class="controls">
      <button onclick="setMode('on')">ON</button>
      <button onclick="setMode('off')" class="secondary">OFF</button>
      <button onclick="setMode('blink')">BLINK</button>
    </div>
    <section class="status">
      <div class="item"><div class="label">IP</div><div id="ip" class="value">...</div></div>
      <div class="item"><div class="label">WiFi RSSI</div><div id="rssi" class="value">...</div></div>
      <div class="item"><div class="label">Uptime</div><div id="uptime" class="value">...</div></div>
      <div class="item"><div class="label">Free heap</div><div id="freeHeap" class="value">...</div></div>
      <div class="item"><div class="label">LED mode</div><div id="ledMode" class="value">...</div></div>
      <div class="item"><div class="label">LED state</div><div id="ledState" class="value">...</div></div>
      <div class="item"><div class="label">HTTP requests</div><div id="requestCount" class="value">...</div></div>
    </section>
  </main>
  <script>
    async function setMode(mode) {
      await fetch('/' + mode);
      await refreshStatus();
    }

    async function refreshStatus() {
      const response = await fetch("/api/status");
      const status = await response.json();
      document.getElementById('ip').textContent = status.ip;
      document.getElementById('rssi').textContent = status.rssi + ' dBm';
      document.getElementById('uptime').textContent = status.uptime;
      document.getElementById('freeHeap').textContent = status.freeHeap + ' bytes';
      document.getElementById('ledMode').textContent = status.ledMode;
      document.getElementById('ledState').textContent = status.ledState;
      document.getElementById('requestCount').textContent = status.requestCount;
    }

    refreshStatus();
    setInterval(refreshStatus, 2000);
  </script>
</body>
</html>
)HTML";
