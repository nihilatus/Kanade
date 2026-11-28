# Fallback host unit-test runner using direct g++ when Python/PlatformIO are blocked by a sandbox.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path

function Find-Gxx {
    $cmd = Get-Command g++.exe -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $candidates = @()
    if ($env:LOCALAPPDATA) {
        $candidates += Join-Path $env:LOCALAPPDATA 'WinLibs\mingw64\bin\g++.exe'
        $winget = Join-Path $env:LOCALAPPDATA 'Microsoft\WinGet\Packages'
        if (Test-Path $winget) {
            Get-ChildItem -Path $winget -Filter 'BrechtSanders.WinLibs*' -Directory -ErrorAction SilentlyContinue | ForEach-Object {
                $candidates += Join-Path $_.FullName 'mingw64\bin\g++.exe'
            }
        }
    }
    foreach ($c in $candidates) {
        if (Test-Path $c) { return $c }
    }
    throw 'g++.exe not found; cannot run direct C++ unit-test fallback.'
}

$Gxx = Find-Gxx
$UnityDir = Join-Path $Root '.pio\libdeps\native\Unity\src'
$AJsonDir = Join-Path $Root '.pio\libdeps\native\ArduinoJson\src'
$UnityC   = Join-Path $UnityDir 'unity.c'

if (-not (Test-Path $UnityC) -or -not (Test-Path $AJsonDir)) {
    throw 'Missing Unity or ArduinoJson under .pio\libdeps\native.'
}

$IniText = Get-Content -Raw -Encoding UTF8 (Join-Path $Root 'platformio.ini')
$NativeStart = $IniText.IndexOf('[env:native]')
if ($NativeStart -lt 0) { throw '[env:native] not found in platformio.ini' }
$NextEnv = $IniText.IndexOf("`n[env:", $NativeStart + 1)
$NativeBlock = if ($NextEnv -lt 0) { $IniText.Substring($NativeStart) } else { $IniText.Substring($NativeStart, $NextEnv - $NativeStart) }
$SrcNames = [regex]::Matches($NativeBlock, '\+<([^>]+)>') | ForEach-Object { $_.Groups[1].Value }

$OutDir = Join-Path $Root 'build\native_fallback'
if (Test-Path $OutDir) { Remove-Item -Recurse -Force $OutDir }
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$CommonWarn = @('-Wall', '-Wextra', '-Wshadow', '-Wformat=2', '-Wundef', '-Wcast-qual', '-Werror')
$Includes   = @('-I', (Join-Path $Root 'include'), '-I', (Join-Path $Root 'test'), '-isystem', $UnityDir, '-isystem', $AJsonDir)

try {
    $UnityObj = Join-Path $OutDir 'unity.o'
    & $Gxx -x c -std=gnu11 -O1 -isystem $UnityDir -c $UnityC -o $UnityObj
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    $SetupC = Join-Path $OutDir 'setup_stub.c'
    $SetupObj = Join-Path $OutDir 'setup_stub.o'
    Set-Content -Encoding Ascii -Path $SetupC -Value 'void setUp(void) {}'
    & $Gxx -x c -std=gnu11 -c $SetupC -o $SetupObj
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    $TeardownC = Join-Path $OutDir 'teardown_stub.c'
    $TeardownObj = Join-Path $OutDir 'teardown_stub.o'
    Set-Content -Encoding Ascii -Path $TeardownC -Value 'void tearDown(void) {}'
    & $Gxx -x c -std=gnu11 -c $TeardownC -o $TeardownObj
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    $ObjFiles = @($UnityObj)
    foreach ($name in $SrcNames) {
        $srcPath = Join-Path $Root "src\$name"
        $stem    = [System.IO.Path]::GetFileNameWithoutExtension($name)
        $objPath = Join-Path $OutDir "src_$stem.o"
        & $Gxx -std=gnu++17 -O1 @CommonWarn -Wmissing-declarations @Includes -c $srcPath -o $objPath
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        $ObjFiles += $objPath
    }

    $Suites = Get-ChildItem -Path (Join-Path $Root 'test') -Directory -Filter 'test_*' | Sort-Object Name
    $Passed = 0
    Push-Location $Root
    try {
        foreach ($suite in $Suites) {
            $testMain = Join-Path $suite.FullName 'test_main.cpp'
            $testSrc  = Get-Content -Raw -Encoding UTF8 $testMain
            $extraObj = @()
            if ($testSrc -notmatch '\bvoid\s+setUp\s*\(')    { $extraObj += $SetupObj }
            if ($testSrc -notmatch '\bvoid\s+tearDown\s*\(') { $extraObj += $TeardownObj }
            $exePath  = Join-Path $OutDir "$($suite.Name).exe"
            & $Gxx -std=gnu++17 -O1 @CommonWarn @Includes $testMain @ObjFiles @extraObj -o $exePath
            if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
            & $exePath
            if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
            $Passed++
        }
    } finally {
        Pop-Location
    }
    Write-Host "[PASS] native-tests (g++ fallback): $Passed suites passed with -Werror"
} finally {
    if (Test-Path $OutDir) { Remove-Item -Recurse -Force $OutDir -ErrorAction SilentlyContinue }
}
