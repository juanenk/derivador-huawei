# Compila y ejecuta las pruebas en PC (Windows). Requiere .venv y una compilacion previa
# del firmware con PlatformIO (descarga ArduinoJson en .pio/libdeps).
$root = Split-Path $PSScriptRoot -Parent
$py = "$root\.venv\Scripts\python.exe"
$out = "$root\.pio\pc"
$json = "$root\.pio\libdeps\esp32dev\ArduinoJson\src"
if (-not (Test-Path $py)) { Write-Host "Falta .venv (ver README, apartado 7)"; exit 1 }
if (-not (Test-Path $json)) { Write-Host "Falta ArduinoJson: compila antes el firmware"; exit 1 }
New-Item -ItemType Directory -Force $out | Out-Null
Push-Location $PSScriptRoot
$script:fails = 0

function Invoke-PcTest($name, $cppArgs) {
  Write-Host "== $name"
  & $py -m ziglang c++ -O2 -std=c++17 -I../src @cppArgs -o "$out\$name.exe"
  if ($LASTEXITCODE -ne 0) { $script:fails++; return }
  & "$out\$name.exe" | Out-Host
  if ($LASTEXITCODE -ne 0) { $script:fails++ }
}

$mock = $null
try {
  Invoke-PcTest 'sim' @('-D_USE_MATH_DEFINES', 'sim_controller.cpp', '../src/controller.cpp')
  Invoke-PcTest 'config' @('-DARDUINOJSON_ENABLE_ARDUINO_STRING=1', '-Istubs', "-I$json", 'test_config.cpp', '../src/config.cpp')
  Invoke-PcTest 'modulator' @('-Istubs', 'test_modulator.cpp', '../src/modulator.cpp')
  Invoke-PcTest 'button' @('test_button.cpp')

  # Inversor simulado para la prueba del lector Modbus
  $mock = Start-Process $py -ArgumentList 'mock_huawei.py', '15020' -WorkingDirectory $PSScriptRoot -PassThru -WindowStyle Hidden
  $ready = $false
  for ($i = 0; $i -lt 40 -and -not $ready; $i++) {
    $c = New-Object Net.Sockets.TcpClient
    try { $c.Connect('127.0.0.1', 15020); $ready = $true } catch { Start-Sleep -Milliseconds 500 } finally { $c.Dispose() }
  }
  if ($ready) { Invoke-PcTest 'huawei' @('-Istubs', 'test_huawei.cpp', '../src/huawei.cpp', '-lws2_32') }
  else { Write-Host 'El inversor simulado no arranca'; $script:fails++ }
} finally {
  # /T: el python de .venv lanza un proceso hijo
  if ($mock) { taskkill /PID $mock.Id /T /F | Out-Null }
  Pop-Location
}
if ($script:fails) { Write-Host "PRUEBAS: $($script:fails) con fallos"; exit 1 }
Write-Host 'PRUEBAS: todo OK'
