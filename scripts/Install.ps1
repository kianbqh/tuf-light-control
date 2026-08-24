[CmdletBinding()]
param(
    [switch]$NoDesktopShortcut
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
$sourceExe = Join-Path $repoRoot 'dist\TufLight.exe'
if (-not (Test-Path -LiteralPath $sourceExe)) {
    throw 'dist\TufLight.exe does not exist. Run build.ps1 first.'
}

$installDir = Join-Path $env:LOCALAPPDATA 'Programs\TufLight'
$installedExe = Join-Path $installDir 'TufLight.exe'
$programsDir = [Environment]::GetFolderPath('Programs')
$startMenuDir = Join-Path $programsDir 'TUF Light Control'
$toggleName = (-join [char[]]@(0x4E3B, 0x673A, 0x706F, 0x5149, 0x5F00, 0x5173)) + '.lnk'
$offName = (-join [char[]]@(0x5173, 0x95ED, 0x4E3B, 0x673A, 0x706F, 0x5149)) + '.lnk'
$onName = (-join [char[]]@(0x5F00, 0x542F, 0x4E3B, 0x673A, 0x706F, 0x5149)) + '.lnk'
$startMenuToggle = Join-Path $startMenuDir $toggleName
$startMenuOff = Join-Path $startMenuDir $offName
$startMenuOn = Join-Path $startMenuDir $onName
$desktopToggle = $null
if (-not $NoDesktopShortcut) {
    $desktop = [Environment]::GetFolderPath('Desktop')
    $desktopToggle = Join-Path $desktop ('TUF ' + $toggleName)
}
$shell = New-Object -ComObject WScript.Shell

$desiredShortcutPaths = @($startMenuToggle, $startMenuOff, $startMenuOn)
if ($null -ne $desktopToggle) {
    $desiredShortcutPaths += $desktopToggle
}
foreach ($desiredShortcutPath in $desiredShortcutPaths) {
    if (Test-Path -LiteralPath $desiredShortcutPath) {
        $existing = $shell.CreateShortcut([string]$desiredShortcutPath)
        if (-not [string]::Equals(
                $existing.TargetPath,
                $installedExe,
                [StringComparison]::OrdinalIgnoreCase)) {
            throw "Shortcut already exists and belongs to another program: $desiredShortcutPath"
        }
    }
}

New-Item -ItemType Directory -Force -Path $installDir, $startMenuDir | Out-Null
Copy-Item -LiteralPath $sourceExe -Destination $installedExe -Force

function New-TufLightShortcut {
    param(
        [Parameter(Mandatory)] [string]$ShortcutPath,
        [Parameter(Mandatory)] [string]$Arguments,
        [Parameter(Mandatory)] [string]$Description
    )
    $resolvedShortcutPath = [IO.Path]::GetFullPath($ShortcutPath)
    if (-not $resolvedShortcutPath.EndsWith('.lnk', [StringComparison]::OrdinalIgnoreCase)) {
        throw "Shortcut path must end with .lnk: $resolvedShortcutPath"
    }
    if (Test-Path -LiteralPath $resolvedShortcutPath) {
        $existing = $shell.CreateShortcut([string]$resolvedShortcutPath)
        if (-not [string]::Equals(
                $existing.TargetPath,
                $installedExe,
                [StringComparison]::OrdinalIgnoreCase)) {
            throw "Shortcut already exists and belongs to another program: $resolvedShortcutPath"
        }
    }
    $shortcut = $shell.CreateShortcut([string]$resolvedShortcutPath)
    $shortcut.TargetPath = $installedExe
    $shortcut.Arguments = $Arguments
    $shortcut.WorkingDirectory = $installDir
    $shortcut.IconLocation = "$installedExe,0"
    $shortcut.Description = $Description
    $shortcut.Save()
}

New-TufLightShortcut `
    -ShortcutPath $startMenuToggle `
    -Arguments '--gui' `
    -Description 'Open the host lighting control window'
New-TufLightShortcut `
    -ShortcutPath $startMenuOff `
    -Arguments '--off' `
    -Description 'Turn off all host Aura lighting'
New-TufLightShortcut `
    -ShortcutPath $startMenuOn `
    -Arguments '--on' `
    -Description 'Restore the default Aura lighting profile'

if (-not $NoDesktopShortcut) {
    New-TufLightShortcut `
        -ShortcutPath $desktopToggle `
        -Arguments '--gui' `
        -Description 'Open the host lighting control window'
}

Write-Host "Installed: $installedExe"
