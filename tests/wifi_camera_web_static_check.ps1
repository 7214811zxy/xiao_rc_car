param([string]$ArduinoCli = 'arduino-cli')
$ErrorActionPreference = 'Stop'
$root = Join-Path $PSScriptRoot '..'
& $ArduinoCli compile --fqbn esp32:esp32:XIAO_ESP32S3:PSRAM=opi (Join-Path $root 'wifiCameraWeb')
if ($LASTEXITCODE -ne 0) { throw 'Camera firmware compilation failed' }
