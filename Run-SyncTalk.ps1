param(
    [string] $Toolchain = 'C:/msys64/mingw64',
    [string] $QtSvgPrefix,
    [switch] $Test,
    [switch] $BuildOnly
)

$ErrorActionPreference = 'Stop'
$prefix = (Resolve-Path -LiteralPath $Toolchain).Path
$env:Path = "$prefix/bin;$env:Path"
$source = $PSScriptRoot
$build = Join-Path $source 'build/windows'
foreach ($tool in 'cmake.exe', 'ninja.exe', 'g++.exe') {
    if (!(Test-Path -LiteralPath "$prefix/bin/$tool")) { throw "Missing $tool in $prefix/bin" }
}
$svgPrefix = if ($QtSvgPrefix) { (Resolve-Path -LiteralPath $QtSvgPrefix).Path } else { $prefix }
$svgConfig = "$svgPrefix/lib/cmake/Qt6Svg"
if (!(Test-Path -LiteralPath "$svgConfig/Qt6SvgConfig.cmake")) {
    throw 'Install mingw-w64-x86_64-qt6-svg from the MSYS2 MINGW64 terminal, then rerun.'
}
$env:Path = "$prefix/bin;$svgPrefix/bin;$env:Path"
if ($Test -and !(Get-Command python -ErrorAction SilentlyContinue)) {
    throw 'Python 3 is required for the TCP and IPC integration tests.'
}
& "$prefix/bin/cmake.exe" -S $source -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$prefix" "-DCMAKE_CXX_COMPILER=$prefix/bin/g++.exe" "-DQt6Svg_DIR=$svgConfig"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& "$prefix/bin/cmake.exe" --build $build --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
if ($Test) {
    & "$prefix/bin/ctest.exe" --test-dir $build --output-on-failure
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
# Stage a fresh portable distribution; never reuse stale DLLs.
$stage = Join-Path $source 'build/portable-stage'
if (Test-Path $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stage | Out-Null
Copy-Item (Join-Path $build 'SyncTalk.exe') $stage
Copy-Item (Join-Path $build 'synctalk-server.exe') $stage
$deploy = @("$prefix/bin/windeployqt6.exe", "$prefix/bin/windeployqt.exe", "$prefix/share/qt6/bin/windeployqt.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (!$deploy) { throw 'Qt deployment tool not found. Install MSYS2 Qt6 base tools.' }
& $deploy --release --compiler-runtime (Join-Path $stage 'SyncTalk.exe')
if ($LASTEXITCODE -ne 0) { throw 'Qt deployment failed.' }
# Resolve MinGW and MSYS2 transitive dependencies, including plugin DLLs.
$seen = @{}
$queue = [System.Collections.Generic.Queue[string]]::new()
Get-ChildItem $stage -Recurse -File | Where-Object { $_.Extension -in '.exe','.dll' } | ForEach-Object { $queue.Enqueue($_.FullName) }
while ($queue.Count) {
    $binary = $queue.Dequeue()
    if ($seen.ContainsKey($binary)) { continue }
    $seen[$binary] = $true
    $imports = & "$prefix/bin/objdump.exe" -p $binary
    if ($LASTEXITCODE -ne 0) { throw "Cannot inspect $binary" }
    foreach ($line in $imports) {
        if ($line -match 'DLL Name:\s*(\S+)') {
            $dll = $Matches[1]
            $dest = Join-Path $stage $dll
            if (Test-Path $dest) { continue }
            $candidate = @("$prefix/bin/$dll", "$svgPrefix/bin/$dll") | Where-Object { Test-Path $_ } | Select-Object -First 1
            if ($candidate) { Copy-Item $candidate $dest; $queue.Enqueue($dest) }
            elseif (!(Test-Path "$env:SystemRoot/System32/$dll") -and $dll -notmatch '^(api-ms-win-|ext-ms-win-)') { throw "Unresolved dependency: $dll" }
        }
    }
}
if (!(Test-Path (Join-Path $stage 'platforms/qwindows.dll'))) { throw 'Missing Windows Qt platform plugin.' }
$portable = Join-Path $source 'Windows-x64'
if (Test-Path $portable) { Remove-Item -LiteralPath $portable -Recurse -Force }
Move-Item -LiteralPath $stage -Destination $portable
Write-Host "Portable distribution: $portable"
if (!$BuildOnly) { Start-Process -FilePath (Join-Path $portable 'SyncTalk.exe') }
