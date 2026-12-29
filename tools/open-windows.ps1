param([Parameter(Mandatory)][string]$Program, [Parameter(Mandatory)][string]$Output)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing, System.Windows.Forms, UIAutomationClient, UIAutomationTypes
New-Item -ItemType Directory -Force $Output | Out-Null
$Output = (Resolve-Path $Output).Path

$data = Join-Path ([IO.Path]::GetTempPath()) "cleanx-$([guid]::NewGuid())"
$folder = Join-Path $data 'Photos'
$screen = [Windows.Forms.Screen]::PrimaryScreen.Bounds
$picture = [Drawing.Bitmap]::new($screen.Width, $screen.Height)
$canvas = [Drawing.Graphics]::FromImage($picture)
$curtain = [Windows.Forms.Form]@{ FormBorderStyle = 'None'; WindowState = 'Maximized'; ShowInTaskbar = $false }

function Copy-Screen {
    [Windows.Forms.Application]::DoEvents()
    $canvas.CopyFromScreen($screen.Location, [Drawing.Point]::Empty, $screen.Size)
}

function Measure-Colours([IntPtr]$Window) {
    if ($Window -eq 0) { return 0 }
    $sides = [Windows.Automation.AutomationElement]::FromHandle($Window).Current.BoundingRectangle
    if ($sides.IsEmpty) { return 0 }
    $inside = [Drawing.Rectangle]::FromLTRB($sides.Left + 10, $sides.Top + 40, $sides.Right - 10, $sides.Bottom - 10)
    $inside.Intersect($screen)
    if ($inside.Width -le 0 -or $inside.Height -le 0) { return 0 }
    Copy-Screen
    $part = $picture.Clone($inside, 'Format32bppRgb')
    $bits = $part.LockBits([Drawing.Rectangle]::new([Drawing.Point]::Empty, $part.Size), 'ReadOnly', 'Format32bppRgb')
    $pixels = [int[]]::new($part.Width * $part.Height)
    [Runtime.InteropServices.Marshal]::Copy($bits.Scan0, $pixels, 0, $pixels.Length)
    $part.UnlockBits($bits)
    $part.Dispose()
    return [Collections.Generic.HashSet[int]]::new($pixels).Count
}

function Show-Window([string]$Name, [string[]]$Arguments) {
    $curtain.TopMost = $true
    $curtain.TopMost = $false
    $app = Start-Process $Program -ArgumentList $Arguments -PassThru
    try {
        $end = (Get-Date).AddSeconds(40)
        do {
            Start-Sleep -Milliseconds 500
            $app.Refresh()
            if ($app.HasExited) { throw "CleanX stopped with code $($app.ExitCode)" }
            $drawn = (Measure-Colours $app.MainWindowHandle) -ge 50
        } until ($drawn -or (Get-Date) -gt $end)
        if ($app.MainWindowHandle -eq 0) { throw 'CleanX shows no window' }
        Start-Sleep -Seconds 6
        Copy-Screen
        $picture.Save((Join-Path $Output "$Name.png"))
        $app.Refresh()
        if ($app.HasExited -or -not $app.Responding) { throw 'CleanX does not answer' }
        $colours = Measure-Colours $app.MainWindowHandle
        Write-Host "The window $Name holds $colours colours"
        if ($colours -lt 50) { throw 'CleanX shows a window and draws nothing in it' }
        [void]$app.CloseMainWindow()
        if (-not $app.WaitForExit(15000)) { throw 'CleanX does not close' }
        if ($app.ExitCode -ne 0) { throw "CleanX closed with code $($app.ExitCode)" }
    } finally {
        if (-not $app.HasExited) {
            $app.Kill()
            $app.WaitForExit()
        }
    }
}

try {
    $curtain.Show()
    New-Item -ItemType Directory -Force "$folder\Voyage", "$folder\Famille" | Out-Null
    [IO.File]::WriteAllBytes("$folder\Voyage\film.mp4", [byte[]]::new(40MB))
    [IO.File]::WriteAllBytes("$folder\Famille\album.zip", [byte[]]::new(15MB))
    Show-Window 'home' @('--data', "`"$data\own`"")
    Show-Window 'analysis' @('--data', "`"$data\own`"", "`"$folder`"")
} finally {
    $curtain.Dispose()
    Remove-Item -Recurse -Force $data
    $canvas.Dispose()
    $picture.Dispose()
}
