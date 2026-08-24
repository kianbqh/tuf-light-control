[CmdletBinding()]
param(
    [ValidatePattern('^\d+\.\d+\.\d+$')]
    [string]$Version = '2.1.0',

    [switch]$SkipBuild
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
$releaseRoot = [IO.Path]::GetFullPath((Join-Path $repoRoot 'release'))
$packageName = "TUF-Light-Control-v$Version-win-x64"
$packageRoot = [IO.Path]::GetFullPath((Join-Path $releaseRoot $packageName))
$zipPath = [IO.Path]::GetFullPath((Join-Path $releaseRoot "$packageName.zip"))
$portablePath = [IO.Path]::GetFullPath((Join-Path $releaseRoot 'TufLight.exe'))
$checksumsPath = [IO.Path]::GetFullPath((Join-Path $releaseRoot 'SHA256SUMS.txt'))
$releasePrefix = $releaseRoot.TrimEnd([IO.Path]::DirectorySeparatorChar) +
    [IO.Path]::DirectorySeparatorChar

foreach ($path in @($packageRoot, $zipPath, $portablePath, $checksumsPath)) {
    if (-not $path.StartsWith($releasePrefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Release path escaped the repository release directory: $path"
    }
}

if (-not $SkipBuild) {
    & (Join-Path $repoRoot 'build.ps1') -Clean
    if ($LASTEXITCODE -ne 0) {
        throw "Build failed with exit code $LASTEXITCODE"
    }
}

$sourceExe = Join-Path $repoRoot 'dist\TufLight.exe'
if (-not (Test-Path -LiteralPath $sourceExe)) {
    throw 'dist\TufLight.exe does not exist. Build the project first.'
}
$actualVersion = (Get-Item -LiteralPath $sourceExe).VersionInfo.FileVersion
if ($actualVersion -ne $Version) {
    throw "Executable version '$actualVersion' does not match package version '$Version'."
}

New-Item -ItemType Directory -Force -Path $releaseRoot | Out-Null
if (Test-Path -LiteralPath $packageRoot) {
    Remove-Item -LiteralPath $packageRoot -Recurse -Force
}
foreach ($path in @($zipPath, $portablePath, $checksumsPath)) {
    if (Test-Path -LiteralPath $path) {
        Remove-Item -LiteralPath $path -Force
    }
}

New-Item -ItemType Directory -Force -Path `
    (Join-Path $packageRoot 'dist'), `
    (Join-Path $packageRoot 'scripts'), `
    (Join-Path $packageRoot 'docs\images') | Out-Null

Copy-Item -LiteralPath $sourceExe -Destination (Join-Path $packageRoot 'dist\TufLight.exe')
Copy-Item -LiteralPath (Join-Path $repoRoot 'scripts\Install.ps1') `
    -Destination (Join-Path $packageRoot 'scripts\Install.ps1')
Copy-Item -LiteralPath (Join-Path $repoRoot 'scripts\Uninstall.ps1') `
    -Destination (Join-Path $packageRoot 'scripts\Uninstall.ps1')
Copy-Item -LiteralPath (Join-Path $repoRoot 'README.md') -Destination $packageRoot
Copy-Item -LiteralPath (Join-Path $repoRoot 'LICENSE') -Destination $packageRoot
Copy-Item -LiteralPath (Join-Path $repoRoot 'CHANGELOG.md') -Destination $packageRoot
Copy-Item -LiteralPath (Join-Path $repoRoot 'CONTRIBUTING.md') -Destination $packageRoot
Copy-Item -LiteralPath (Join-Path $repoRoot 'SECURITY.md') -Destination $packageRoot
Copy-Item -LiteralPath (Join-Path $repoRoot 'docs\VALIDATION.md') `
    -Destination (Join-Path $packageRoot 'docs\VALIDATION.md')
Copy-Item -LiteralPath (Join-Path $repoRoot 'docs\images\app-icon.png') `
    -Destination (Join-Path $packageRoot 'docs\images\app-icon.png')
Copy-Item -LiteralPath (Join-Path $repoRoot 'docs\images\app-window.png') `
    -Destination (Join-Path $packageRoot 'docs\images\app-window.png')

Compress-Archive -LiteralPath $packageRoot -DestinationPath $zipPath -CompressionLevel Optimal
Copy-Item -LiteralPath $sourceExe -Destination $portablePath

$checksumLines = foreach ($path in @($portablePath, $zipPath)) {
    $hash = Get-FileHash -Algorithm SHA256 -LiteralPath $path
    '{0}  {1}' -f $hash.Hash, (Split-Path -Leaf $path)
}
[IO.File]::WriteAllLines($checksumsPath, $checksumLines, [Text.UTF8Encoding]::new($false))

Get-Item -LiteralPath $portablePath, $zipPath, $checksumsPath |
    Select-Object Name, Length, FullName
