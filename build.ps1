[CmdletBinding()]
param(
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'
$repoRoot = $PSScriptRoot
$sourceDir = Join-Path $repoRoot 'src'
$buildDir = Join-Path $repoRoot 'build'
$distDir = Join-Path $repoRoot 'dist'

if ($Clean) {
    if (Test-Path -LiteralPath $buildDir) {
        Remove-Item -LiteralPath $buildDir -Recurse -Force
    }
    if (Test-Path -LiteralPath $distDir) {
        Remove-Item -LiteralPath $distDir -Recurse -Force
    }
}

New-Item -ItemType Directory -Force -Path $buildDir, $distDir | Out-Null

$gcc = (Get-Command gcc.exe -ErrorAction Stop).Source
$windres = (Get-Command windres.exe -ErrorAction Stop).Source
$compilerTarget = (& $gcc -dumpmachine).Trim()
if ($compilerTarget -notmatch '^x86_64-.*-mingw32$') {
    throw "An x64 MinGW-w64 compiler is required; found target '$compilerTarget'."
}
$resourceObject = Join-Path $buildDir 'app.res.o'
$output = Join-Path $distDir 'TufLight.exe'

& $windres `
    '--input-format=rc' `
    '--output-format=coff' `
    (Join-Path $sourceDir 'app.rc') `
    $resourceObject
if ($LASTEXITCODE -ne 0) {
    throw "windres failed with exit code $LASTEXITCODE"
}

$compilerArgs = @(
    '-std=c11',
    '-Os',
    '-s',
    '-Wall',
    '-Wextra',
    '-Wpedantic',
    '-Werror',
    '-ffunction-sections',
    '-fdata-sections',
    '-fno-ident',
    '-fno-asynchronous-unwind-tables',
    '-municode',
    '-mwindows',
    '-static-libgcc',
    '-Wl,--gc-sections,--build-id=none,--no-insert-timestamp,--nxcompat,--dynamicbase',
    (Join-Path $sourceDir 'main.c'),
    $resourceObject,
    '-o',
    $output,
    '-lwinhttp',
    '-ladvapi32',
    '-lshell32',
    '-luser32',
    '-lgdi32'
)

& $gcc @compilerArgs
if ($LASTEXITCODE -ne 0) {
    throw "gcc failed with exit code $LASTEXITCODE"
}

$file = Get-Item -LiteralPath $output
$hash = Get-FileHash -LiteralPath $output -Algorithm SHA256
[PSCustomObject]@{
    Output = $file.FullName
    Bytes = $file.Length
    SHA256 = $hash.Hash
} | Format-List
