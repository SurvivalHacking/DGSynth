param([string]$Compiler = 'g++', [string]$Node = 'node')
$ErrorActionPreference = 'Stop'
$sketchDirectory = Split-Path -Parent $PSScriptRoot
$buildDirectory = Join-Path $PSScriptRoot '.build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
$options = @('-std=c++17', '-O0', '-g', '-I', $sketchDirectory)
if ([IO.Path]::GetFileNameWithoutExtension($Compiler) -eq 'zig') { $options = @('c++') + $options }
$source = Join-Path $PSScriptRoot 'security_check.cpp'
$binary = Join-Path $buildDirectory 'security_check.exe'
& $Compiler @options $source '-o' $binary
if ($LASTEXITCODE -ne 0) { throw 'Compilazione security_check fallita' }
& $binary
if ($LASTEXITCODE -ne 0) { throw 'Test C++ sicurezza fallito' }
& $Node (Join-Path $PSScriptRoot 'security_web_check.cjs')
if ($LASTEXITCODE -ne 0) { throw 'Test JavaScript sicurezza fallito' }
