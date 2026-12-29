$ErrorActionPreference = "Stop"

$sketchPath = Join-Path $PSScriptRoot "..\wifiLedWeb\wifiLedWeb.ino"
$webPagePath = Join-Path $PSScriptRoot "..\wifiLedWeb\WebPage.h"
$readmePath = Join-Path $PSScriptRoot "..\wifiLedWeb\README.md"

function Assert-FileExists($path) {
  if (-not (Test-Path $path)) {
    throw "Missing required file: $path"
  }
}

function Assert-Contains($text, $pattern, $label) {
  if ($text -notmatch $pattern) {
    throw "Missing $label. Pattern: $pattern"
  }
}

Assert-FileExists $sketchPath
Assert-FileExists $webPagePath
Assert-FileExists $readmePath

$sketch = Get-Content -Raw -Path $sketchPath
$webPage = Get-Content -Raw -Path $webPagePath
$readme = Get-Content -Raw -Path $readmePath

Assert-Contains $sketch '#include\s+<WiFi\.h>' "WiFi library include"
Assert-Contains $sketch '#include\s+<WebServer\.h>' "WebServer library include"
Assert-Contains $sketch '#include\s+"WebPage\.h"' "local web page include"
Assert-Contains $sketch 'WebServer\s+server\(80\)' "HTTP server on port 80"
Assert-Contains $sketch 'WIFI_SSID' "Wi-Fi SSID placeholder"
Assert-Contains $sketch 'LED_MODE_ON' "LED on mode"
Assert-Contains $sketch 'LED_MODE_OFF' "LED off mode"
Assert-Contains $sketch 'LED_MODE_BLINK' "LED blink mode"
Assert-Contains $sketch 'handleStatusJson' "JSON status endpoint"
Assert-Contains $sketch 'printStatusToSerial' "serial status reporter"
Assert-Contains $sketch 'WiFi\.RSSI\(\)' "Wi-Fi signal reporting"
Assert-Contains $sketch 'ESP\.getFreeHeap\(\)' "free heap reporting"
Assert-Contains $sketch 'server\.on\("/api/status"' "web status API route"
Assert-Contains $sketch 'LOW.*HIGH|HIGH.*LOW' "active-low LED handling"
Assert-Contains $sketch 'server\.send\(200,\s*"text/html",\s*WEB_PAGE_HTML\)' "HTML served from module"

Assert-Contains $webPage 'const\s+char\s+WEB_PAGE_HTML\[\]\s+PROGMEM' "HTML stored in PROGMEM"
Assert-Contains $webPage 'fetch\("/api/status"\)' "browser status refresh"
Assert-Contains $webPage 'XIAO ESP32S3 LED Control' "web page title"

if ($sketch -match 'String\s+buildPageHtml\s*\(') {
  throw "HTML should live in WebPage.h, not in buildPageHtml() inside wifiLedWeb.ino"
}

Assert-Contains $readme 'XIAO_ESP32S3' "board selection instructions"
Assert-Contains $readme 'YOUR_WIFI_NAME' "SSID editing instructions"
Assert-Contains $readme 'Serial Monitor' "serial monitor instructions"
Assert-Contains $readme 'http://192\.168\.' "browser URL example"
Assert-Contains $readme 'WebPage\.h' "modular HTML explanation"

Write-Host "Wi-Fi LED web static check passed."
