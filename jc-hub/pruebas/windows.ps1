# Recorrido real en Windows: instala JC Hub, lo abre y, desde su ventana, instala y abre JC Lyrics.
$ErrorActionPreference = 'Stop'
$instalador = (Get-Item instaladores\JC-Hub-*-Windows.exe)[0].FullName
Start-Process $instalador -ArgumentList '/S' -Wait
$programa = "$env:LOCALAPPDATA\Programs\jc-hub\JC Hub.exe"
if (!(Test-Path $programa)) { throw 'JC Hub no quedó instalado' }

# Un JC Stream de mentira, para comprobar que se descarga, se instala y se abre
$origen = "$env:TEMP\jc-stream-prueba"
New-Item -ItemType Directory -Force "$origen\bin\64bit" | Out-Null
Copy-Item "$env:SystemRoot\System32\PING.EXE" "$origen\bin\64bit\JCStream.exe"
Compress-Archive "$origen\*" "$env:TEMP\jc-stream-0.0.1-windows-x64.zip" -Force

# El catálogo de este cambio, no el de main
$env:JC_HUB_CATALOGO = "https://raw.githubusercontent.com/$env:GITHUB_REPOSITORY/$env:GITHUB_SHA/jc-hub/"
Start-Process $programa -ArgumentList '--remote-debugging-port=9222'
node pruebas/windows.js
if ($LASTEXITCODE) { throw 'Falló el recorrido' }
