param([Parameter(Mandatory)][string]$Program, [Parameter(Mandatory)][string]$Output)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
New-Item -ItemType Directory -Force $Output | Out-Null
$Output = (Resolve-Path $Output).Path

$data = Join-Path ([IO.Path]::GetTempPath()) "cleanx-$([guid]::NewGuid())"
$folder = Join-Path $data 'Photos'

function Show-Window([string]$Name, [string[]]$Arguments) {
    $app = Start-Process $Program -ArgumentList $Arguments -PassThru
    try {
        $end = (Get-Date).AddSeconds(40)
        do {
            Start-Sleep -Milliseconds 500
            $app.Refresh()
            if ($app.HasExited) { throw "CleanX stopped with code $($app.ExitCode)" }
        } until ($app.MainWindowHandle -ne 0 -or (Get-Date) -gt $end)
        if ($app.MainWindowHandle -eq 0) { throw 'CleanX shows no window' }
        Start-Sleep -Seconds 6
        $screen = [Windows.Forms.Screen]::PrimaryScreen.Bounds
        $picture = [Drawing.Bitmap]::new($screen.Width, $screen.Height)
        $canvas = [Drawing.Graphics]::FromImage($picture)
        $canvas.CopyFromScreen($screen.Location, [Drawing.Point]::Empty, $screen.Size)
        $picture.Save((Join-Path $Output "$Name.png"))
        $canvas.Dispose()
        $picture.Dispose()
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
}
