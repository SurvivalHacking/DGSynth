param([string]$Compiler = 'g++')

$ErrorActionPreference = 'Stop'
$sketchDirectory = Split-Path -Parent $PSScriptRoot
$buildDirectory = Join-Path $PSScriptRoot '.build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
$compilerOptions = @('-std=c++17', '-O0', '-g', '-I', $sketchDirectory)
if ([IO.Path]::GetFileNameWithoutExtension($Compiler) -eq 'zig') {
    $compilerOptions = @('c++') + $compilerOptions
}

foreach ($test in @('midi_check', 'regression_check', 'save_check')) {
    $source = Join-Path $PSScriptRoot "$test.cpp"
    $binary = Join-Path $buildDirectory "$test.exe"
    & $Compiler @compilerOptions $source '-o' $binary
    if ($LASTEXITCODE -ne 0) { throw "Compilazione fallita: $test" }
    if ($test -eq 'regression_check') {
        foreach ($case in @('duration', 'buffers', 'escaping')) {
            & $binary $case
            if ($LASTEXITCODE -ne 0) { throw "Test fallito: $test/$case" }
            Write-Output "$test/$case PASS"
        }
    } else {
        & $binary
        if ($LASTEXITCODE -ne 0) { throw "Test fallito: $test" }
        Write-Output "$test PASS"
    }
}
