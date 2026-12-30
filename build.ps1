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
    # Link an inert data export. No DLL entry point, runtime or FasterMP code.
    $linker = Join-Path (Split-Path -Parent $compiler) 'ld.lld.exe'
    & $compiler '-c' '../tests/module_marker.c' '-o' 'marker.obj'
    if ($LASTEXITCODE) { throw 'Marker compilation failed.' }
    & $linker '-flavor' 'link' '/dll' '/noentry' '/nodefaultlib' '/out:marker.dll' 'marker.obj'
    if ($LASTEXITCODE) { throw 'Marker link failed.' }
    $suite = Join-Path $build ([guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $suite | Out-Null
    $files = @('ScooterUnlimited.asi', 'sixm.dll', 'sixm_host.dll')
    Push-Location $suite
    try {
        Copy-Item -LiteralPath '..\ScooterUnlimited.asi' -Destination $files[0]
        foreach ($name in $files[1..2]) {
            Copy-Item -LiteralPath '..\marker.dll' -Destination $name
        }
        & (Join-Path $build 'tests.exe')
        if ($LASTEXITCODE) { throw 'Plugin tests failed.' }
    } finally {
        Pop-Location
        foreach ($name in $files) {
            $path = Join-Path $suite $name
            if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path }
        }
        [System.IO.Directory]::Delete($suite, $false)
    }
    Get-FileHash -LiteralPath '.\ScooterUnlimited.asi' -Algorithm SHA256
} finally {
    $env:TMP = $oldTmp
    $env:TEMP = $oldTemp
    Pop-Location
}
