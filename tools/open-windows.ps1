param([Parameter(Mandatory)][string]$Program, [Parameter(Mandatory)][string]$Output)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing, System.Windows.Forms, UIAutomationClient, UIAutomationTypes
New-Item -ItemType Directory -Force $Output | Out-Null
$Output = (Resolve-Path $Output).Path

$data = Join-Path ([IO.Path]::GetTempPath()) "cleanx-$([guid]::NewGuid())"
$folder = Join-Path $data 'Photos'
$screen = [Windows.Forms.Screen]::PrimaryScreen
$picture = [Drawing.Bitmap]::new($screen.Bounds.Width, $screen.Bounds.Height)
$canvas = [Drawing.Graphics]::FromImage($picture)

function Get-Pixels([IntPtr]$Window) {
    $pixels = [int[]]@()
    if ($Window -eq 0) { return , $pixels }
    $sides = [Windows.Automation.AutomationElement]::FromHandle($Window).Current.BoundingRectangle
    if ($sides.IsEmpty) { return , $pixels }
    $inside = [Drawing.Rectangle]::FromLTRB($sides.Left + 10, $sides.Top + 40, $sides.Right - 10, $sides.Bottom - 10)
    $inside.Intersect($screen.WorkingArea)
    if ($inside.Width -le 0 -or $inside.Height -le 0) { return , $pixels }
    $canvas.CopyFromScreen($screen.Bounds.Location, [Drawing.Point]::Empty, $screen.Bounds.Size)
    $part = $picture.Clone($inside, 'Format32bppRgb')
    $bits = $part.LockBits([Drawing.Rectangle]::new([Drawing.Point]::Empty, $part.Size), 'ReadOnly', 'Format32bppRgb')
    $pixels = [int[]]::new($part.Width * $part.Height)
    [Runtime.InteropServices.Marshal]::Copy($bits.Scan0, $pixels, 0, $pixels.Length)
    $part.UnlockBits($bits)
    $part.Dispose()
    return , $pixels
}

function Show-Window([string]$Name, [string[]]$Arguments) {
    $app = Start-Process $Program -ArgumentList $Arguments -PassThru
    try {
        $clock = [Diagnostics.Stopwatch]::StartNew()
        $limit = 40
        $drawn = $false
        $still = 0
        $pixels = [int[]]@()
        do {
            Start-Sleep -Milliseconds 500
            $app.Refresh()
            if ($app.HasExited) { throw "CleanX stopped with code $($app.ExitCode)" }
            $before = $pixels
            $pixels = Get-Pixels $app.MainWindowHandle
            $colours = [Collections.Generic.HashSet[int]]::new($pixels).Count
            if (-not $drawn -and $colours -ge 50) {
                $drawn = $true
                $limit = $clock.Elapsed.TotalSeconds + 6
            }
            $still = if ($drawn -and [Linq.Enumerable]::SequenceEqual($before, $pixels)) { $still + 1 } else { 0 }
            Write-Host ('{0} after {1:n1} s: {2} colours, unchanged {3} times' -f $Name, $clock.Elapsed.TotalSeconds, $colours, $still)
        } until ($still -eq 2 -or $clock.Elapsed.TotalSeconds -gt $limit)
        if ($app.MainWindowHandle -eq 0) { throw 'CleanX shows no window' }
        $picture.Save((Join-Path $Output "$Name.png"))
        if (-not $drawn) { throw 'CleanX shows a window and draws nothing in it' }
        $app.Refresh()
        if ($app.HasExited -or -not $app.Responding) { throw 'CleanX does not answer' }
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
    New-Item -ItemType Directory -Force "$folder\Voyage", "$folder\Famille" | Out-Null
    [IO.File]::WriteAllBytes("$folder\Voyage\film.mp4", [byte[]]::new(40MB))
    [IO.File]::WriteAllBytes("$folder\Famille\album.zip", [byte[]]::new(15MB))
    Show-Window 'home' @('--data', "`"$data\own`"")
    Show-Window 'analysis' @('--data', "`"$data\own`"", "`"$folder`"")
} finally {
    Remove-Item -Recurse -Force $data
    $canvas.Dispose()
    $picture.Dispose()
}
