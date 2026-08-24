[CmdletBinding()]
param(
    [ValidateSet('Snapshot', 'Toggle', 'Repair')]
    [string]$Mode = 'Snapshot',

    [ValidateSet(0, 5)]
    [int]$ExpectedAuraResult = 5,

    [Parameter(Mandatory)]
    [string]$ScreenshotPath
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
$executable = Join-Path $repoRoot 'dist\TufLight.exe'
if (-not (Test-Path -LiteralPath $executable)) {
    throw "Missing executable: $executable"
}
if (Get-Process -Name TufLight -ErrorAction SilentlyContinue) {
    throw 'Close the existing TUF Light Control window before running this test.'
}

Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;

public static class TufGuiNativeProbe
{
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT
    {
        public int Left;
        public int Top;
        public int Right;
        public int Bottom;
    }

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr FindWindowW(string className, string title);

    [DllImport("user32.dll")]
    public static extern IntPtr GetDlgItem(IntPtr window, int identifier);

    [DllImport("user32.dll")]
    public static extern bool IsWindowEnabled(IntPtr window);

    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr window);

    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr window, out RECT rectangle);

    [DllImport("user32.dll")]
    public static extern bool PrintWindow(IntPtr window, IntPtr deviceContext, uint flags);

    [DllImport("user32.dll")]
    public static extern IntPtr SendMessageW(
        IntPtr window,
        uint message,
        IntPtr wParam,
        IntPtr lParam);

    [DllImport("user32.dll")]
    public static extern bool PostMessageW(
        IntPtr window,
        uint message,
        IntPtr wParam,
        IntPtr lParam);
}
'@

function Wait-Until {
    param(
        [Parameter(Mandatory)]
        [scriptblock]$Condition,

        [int]$Attempts = 100,

        [int]$DelayMilliseconds = 100
    )

    for ($attempt = 0; $attempt -lt $Attempts; $attempt++) {
        if (& $Condition) {
            return $true
        }
        Start-Sleep -Milliseconds $DelayMilliseconds
    }
    return $false
}

function Save-WindowImage {
    param(
        [Parameter(Mandatory)]
        [IntPtr]$Window,

        [Parameter(Mandatory)]
        [string]$Path
    )

    $rectangle = New-Object TufGuiNativeProbe+RECT
    if (-not [TufGuiNativeProbe]::GetWindowRect($Window, [ref]$rectangle)) {
        throw 'GetWindowRect failed.'
    }
    $width = $rectangle.Right - $rectangle.Left
    $height = $rectangle.Bottom - $rectangle.Top
    $bitmap = New-Object System.Drawing.Bitmap($width, $height)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $deviceContext = $graphics.GetHdc()
    try {
        $printed = [TufGuiNativeProbe]::PrintWindow($Window, $deviceContext, 2)
    } finally {
        $graphics.ReleaseHdc($deviceContext)
        $graphics.Dispose()
    }
    try {
        $directory = Split-Path -Parent $Path
        if ($directory -and -not (Test-Path -LiteralPath $directory)) {
            New-Item -ItemType Directory -Force -Path $directory | Out-Null
        }
        $bitmap.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png)
    } finally {
        $bitmap.Dispose()
    }
    if (-not $printed) {
        throw 'PrintWindow failed.'
    }
}

$process = $null
$window = [IntPtr]::Zero
$completed = $false
$enteredBusyState = $false
$windowReadyMilliseconds = 0
$controlReadyMilliseconds = 0
$operationMilliseconds = 0
try {
    $launchStopwatch = [Diagnostics.Stopwatch]::StartNew()
    $process = Start-Process -FilePath $executable -ArgumentList '--gui' `
        -WindowStyle Normal -PassThru
    $windowReady = Wait-Until -Attempts 100 -Condition {
        $script:window = [TufGuiNativeProbe]::FindWindowW(
            'TufLightControl.Window.v2',
            'TUF Light Control')
        $script:window -ne [IntPtr]::Zero
    }
    if (-not $windowReady) {
        throw 'The GUI window was not created.'
    }
    $windowReadyMilliseconds = $launchStopwatch.ElapsedMilliseconds

    $hostSwitch = [TufGuiNativeProbe]::GetDlgItem($window, 1001)
    $actionButton = [TufGuiNativeProbe]::GetDlgItem($window, 1003)
    if ($hostSwitch -eq [IntPtr]::Zero) {
        throw 'The host-light switch was not created.'
    }
    if ($Mode -eq 'Repair') {
        $actionReady = Wait-Until -Attempts 150 -Condition {
            [TufGuiNativeProbe]::IsWindowVisible($actionButton) -and
            [TufGuiNativeProbe]::IsWindowEnabled($actionButton)
        }
        if (-not $actionReady) {
            throw 'The ASUS service repair button did not become available.'
        }
        $controlReadyMilliseconds = $launchStopwatch.ElapsedMilliseconds
        $operationStopwatch = [Diagnostics.Stopwatch]::StartNew()
        [void][TufGuiNativeProbe]::SendMessageW(
            $window,
            0x0111,
            [IntPtr]1003,
            $actionButton)
        $enteredBusyState = Wait-Until -Attempts 30 -Condition {
            -not [TufGuiNativeProbe]::IsWindowVisible($actionButton)
        }
        if ($enteredBusyState) {
            $completed = Wait-Until -Attempts 900 -Condition {
                [TufGuiNativeProbe]::IsWindowEnabled($hostSwitch)
            }
        }
        $operationMilliseconds = $operationStopwatch.ElapsedMilliseconds
    } else {
        $switchReady = Wait-Until -Attempts 150 -Condition {
            [TufGuiNativeProbe]::IsWindowEnabled($hostSwitch)
        }
        if (-not $switchReady) {
            throw 'The host-light switch did not become available.'
        }
        $controlReadyMilliseconds = $launchStopwatch.ElapsedMilliseconds
    }

    if ($Mode -eq 'Toggle') {
        $operationStopwatch = [Diagnostics.Stopwatch]::StartNew()
        # WM_COMMAND + BN_CLICKED targets the same path as a mouse/keyboard click.
        [void][TufGuiNativeProbe]::SendMessageW(
            $window,
            0x0111,
            [IntPtr]1001,
            $hostSwitch)
        $enteredBusyState = Wait-Until -Attempts 30 -Condition {
            -not [TufGuiNativeProbe]::IsWindowEnabled($hostSwitch)
        }
        if ($enteredBusyState) {
            $completed = Wait-Until -Attempts 450 -Condition {
                [TufGuiNativeProbe]::IsWindowEnabled($hostSwitch)
            }
        }
        $operationMilliseconds = $operationStopwatch.ElapsedMilliseconds
    } elseif ($Mode -eq 'Snapshot') {
        $completed = $true
    }

    Save-WindowImage -Window $window -Path $ScreenshotPath
    $api = Invoke-RestMethod `
        -Uri 'http://127.0.0.1:27339/AuraSDK/AuraDevice' `
        -Method Get `
        -TimeoutSec 10
    $markerPath = Join-Path $env:LOCALAPPDATA 'TufLight\off.state'
    $process.Refresh()
    [PSCustomObject]@{
        Mode = $Mode
        EnteredBusyState = $enteredBusyState
        Completed = $completed
        HostSwitchEnabled = [TufGuiNativeProbe]::IsWindowEnabled($hostSwitch)
        ActionButtonVisible = [TufGuiNativeProbe]::IsWindowVisible($actionButton)
        AuraResult = [int]$api.result
        MarkerExists = Test-Path -LiteralPath $markerPath
        WindowReadyMilliseconds = $windowReadyMilliseconds
        ControlReadyMilliseconds = $controlReadyMilliseconds
        OperationMilliseconds = $operationMilliseconds
        WorkingSetMiB = [Math]::Round($process.WorkingSet64 / 1MB, 2)
        PrivateMemoryMiB = [Math]::Round($process.PrivateMemorySize64 / 1MB, 2)
        Screenshot = (Resolve-Path -LiteralPath $ScreenshotPath).Path
    } | Format-List
    if (Test-Path -LiteralPath $markerPath) {
        Get-Content -LiteralPath $markerPath
    }

    if (-not $completed) {
        throw 'The GUI operation did not return to a stable switch state.'
    }
    if ([int]$api.result -ne $ExpectedAuraResult) {
        throw "Expected Aura result $ExpectedAuraResult, got $($api.result)."
    }
} finally {
    if ($window -ne [IntPtr]::Zero) {
        [void][TufGuiNativeProbe]::PostMessageW(
            $window,
            0x0010,
            [IntPtr]::Zero,
            [IntPtr]::Zero)
    }
    if ($null -ne $process -and -not $process.HasExited) {
        if (-not $process.WaitForExit(10000)) {
            Stop-Process -Id $process.Id -Force
        }
    }
}
