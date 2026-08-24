[CmdletBinding()]
param(
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
$installDir = Join-Path $env:LOCALAPPDATA 'Programs\TufLight'
$installedExe = Join-Path $installDir 'TufLight.exe'
$stateDir = Join-Path $env:LOCALAPPDATA 'TufLight'
$stateMarker = Join-Path $stateDir 'off.state'
$programsDir = [Environment]::GetFolderPath('Programs')
$startMenuDir = Join-Path $programsDir 'TUF Light Control'
$desktop = [Environment]::GetFolderPath('Desktop')

if ((Test-Path -LiteralPath $installedExe) -and
    (Test-Path -LiteralPath $stateMarker)) {
    $process = Start-Process `
        -FilePath $installedExe `
        -ArgumentList '--on', '--quiet' `
        -WindowStyle Hidden `
        -PassThru `
        -Wait
    if ($process.ExitCode -ne 0) {
        if (-not $Force) {
            throw "Aura restore did not complete (exit code $($process.ExitCode)). Uninstall stopped with the executable and recovery marker intact. Re-run with -Force only if abandoning recovery is intentional."
        }
        Write-Warning "Aura ownership or release could not be confirmed (exit code $($process.ExitCode)); -Force allows removal without recovery guarantees."
    }
} elseif (Test-Path -LiteralPath $stateMarker) {
    if (-not $Force) {
        throw 'The state marker exists but the installed executable is missing. Uninstall stopped; restore TufLight.exe or re-run with -Force only if abandoning recovery is intentional.'
    }
    Write-Warning 'The state marker exists but the installed executable is missing; no Aura session was force-released.'
}

$toggleName = (-join [char[]]@(0x4E3B, 0x673A, 0x706F, 0x5149, 0x5F00, 0x5173)) + '.lnk'
$offName = (-join [char[]]@(0x5173, 0x95ED, 0x4E3B, 0x673A, 0x706F, 0x5149)) + '.lnk'
$onName = (-join [char[]]@(0x5F00, 0x542F, 0x4E3B, 0x673A, 0x706F, 0x5149)) + '.lnk'
$shortcutPaths = @(
    (Join-Path $startMenuDir $toggleName),
    (Join-Path $startMenuDir $offName),
    (Join-Path $startMenuDir $onName),
    (Join-Path $desktop ('TUF ' + $toggleName))
)
$shell = New-Object -ComObject WScript.Shell
foreach ($shortcutPath in $shortcutPaths) {
    if (Test-Path -LiteralPath $shortcutPath) {
        $shortcut = $shell.CreateShortcut($shortcutPath)
        if ([string]::Equals(
                $shortcut.TargetPath,
                $installedExe,
                [StringComparison]::OrdinalIgnoreCase)) {
            Remove-Item -LiteralPath $shortcutPath -Force
        } else {
            Write-Warning "Shortcut belongs to another program and was preserved: $shortcutPath"
        }
    }
}

$knownFiles = @(
    $installedExe,
    $stateMarker,
    (Join-Path $stateDir 'off.state.tmp')
)
foreach ($knownFile in $knownFiles) {
    if (Test-Path -LiteralPath $knownFile) {
        Remove-Item -LiteralPath $knownFile -Force
    }
}

$ownedDirectories = @($startMenuDir, $installDir, $stateDir)
foreach ($ownedDirectory in $ownedDirectories) {
    if ((Test-Path -LiteralPath $ownedDirectory) -and
        (Get-ChildItem -LiteralPath $ownedDirectory -Force | Measure-Object).Count -eq 0) {
        Remove-Item -LiteralPath $ownedDirectory -Force
    }
}

Write-Host 'TUF Light Control was removed.'
