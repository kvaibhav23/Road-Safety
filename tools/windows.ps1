# SANKET on Windows without make.  Written but NOT TRIED on a Windows computer.
#   powershell -ExecutionPolicy Bypass -File tools\windows.ps1 setup | check | studio | cad | drawings | firmware
# Tests that compile C++ on the laptop (test, scenarios, batch) need WSL: see README.md
param([Parameter(Mandatory=$true)][ValidateSet("setup","check","studio","cad","drawings","firmware")][string]$What)
$ErrorActionPreference = "Stop"
Set-Location (Join-Path $PSScriptRoot "..")
$py = ".venv\Scripts\python.exe"
function Run([string]$exe, [string[]]$a) { & $exe @a; if ($LASTEXITCODE -ne 0) { throw "$exe $a failed" } }
switch ($What) {
  "setup"    { if (-not (Test-Path $py)) { Run "py" @("-3.12", "-m", "venv", ".venv") }; Run $py @("-m", "pip", "install", "-r", "tools/requirements.txt", "platformio>=6.1.16"); Push-Location studio; Run "npm.cmd" @("install", "--no-audit", "--no-fund"); Pop-Location }
  "check"    { Run $py @("tools/check_pack.py") }
  "studio"   { Push-Location studio; Run "npm.cmd" @("run", "build"); Run "npm.cmd" @("run", "preview", "--", "--open"); Pop-Location }
  "cad"      { foreach ($m in "SANKET-4","SANKET-2","prototype","exploded") { Run $py @("cad/build.py", $m) } }
  "drawings" { Run $py @("tools/gen_drawings.py") }
  "firmware" { Run $py @("tools/build_firmware.py") }
}
