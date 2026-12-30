param([string]$Clang = 'clang.exe')
$ErrorActionPreference = 'Stop'
$compiler = (Get-Command -Name $Clang -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$build = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Path $build -Force | Out-Null
$oldTemp = $env:TEMP
$oldTmp = $env:TMP
Push-Location $build
try {
    $env:TMP = $env:TEMP = $build
    $flags = @('-std=c17', '-Wall', '-Wextra', '-Werror', '-O2', '-I../sdk', '-s', '-Wl,--no-insert-timestamp')
    & $compiler @flags '-shared' '../credits.c' '-o' 'ScooterUnlimited.asi'
    if ($LASTEXITCODE) { throw 'Plugin compilation failed.' }
    & $compiler @flags '../tests.c' '-o' 'tests.exe'
    if ($LASTEXITCODE) { throw 'Test compilation failed.' }
    & (Join-Path $build 'tests.exe')
    if ($LASTEXITCODE) { throw 'Plugin tests failed.' }
    Get-FileHash -LiteralPath '.\ScooterUnlimited.asi' -Algorithm SHA256
} finally {
    $env:TMP = $oldTmp
    $env:TEMP = $oldTemp
    Pop-Location
}
