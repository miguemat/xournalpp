# Xournal++ OCR Live - helper for the handwriting recognition built into Windows
#
# Xournal++ starts this script once (persistent mode) and sends it one request per line of handwriting on the
# standard input:
#
#     XOURNALPP-INK 1
#     LANGUAGE es-ES
#     STROKES <n>
#     POINTS <k>
#     <x> <y>          (k lines, coordinates in points = 1/72 inch)
#     ...
#     END
#
# For each request it prints one line: "OK <text>" or "ERR <message>".
#
# It uses the Windows.UI.Input.Inking recognizer of Windows 10/11 through Windows PowerShell 5.1 (powershell.exe).
# The handwriting recognizer of the chosen language must be installed:
#   Settings > Time & language > Language & region > (language) > Language options > Handwriting.
#
# License: GNU GPLv2 or later

param(
    [string]$Language = "es-ES"
)

$ErrorActionPreference = "Stop"
[Console]::InputEncoding = [System.Text.Encoding]::UTF8
[Console]::OutputEncoding = New-Object System.Text.UTF8Encoding($false)

function Write-Answer([string]$line) {
    [Console]::Out.WriteLine($line)
    [Console]::Out.Flush()
}

try {
    Add-Type -AssemblyName System.Runtime.WindowsRuntime
    $null = [Windows.UI.Input.Inking.InkRecognizerContainer, Windows.UI.Input.Inking, ContentType = WindowsRuntime]
    $null = [Windows.UI.Input.Inking.InkStrokeContainer, Windows.UI.Input.Inking, ContentType = WindowsRuntime]
    $null = [Windows.UI.Input.Inking.InkStrokeBuilder, Windows.UI.Input.Inking, ContentType = WindowsRuntime]
    $null = [Windows.UI.Input.Inking.InkRecognitionResult, Windows.UI.Input.Inking, ContentType = WindowsRuntime]
} catch {
    # Answer every request with the error, so that Xournal++ can show it
    $startupError = "Windows handwriting recognition is not available: " + $_.Exception.Message
}

# Generic helper to wait for a WinRT IAsyncOperation<T>
$asTaskGeneric = [System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
    $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and
    $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'
} | Select-Object -First 1

function Wait-Operation($operation, [Type]$resultType) {
    $task = $asTaskGeneric.MakeGenericMethod($resultType).Invoke($null, @($operation))
    $null = $task.Wait(-1)
    return $task.Result
}

# Names of the Microsoft recognizers are localized; match them with patterns (case-insensitive)
$recognizerPatterns = @{
    "es-ES" = @{ Include = "espa"; Exclude = "xico|argentin" }
    "es-MX" = @{ Include = "xico"; Exclude = "" }
    "es-AR" = @{ Include = "argentin"; Exclude = "" }
    "en-US" = @{ Include = "english.*(us|united states)"; Exclude = "" }
    "en-GB" = @{ Include = "english.*(uk|united kingdom)"; Exclude = "" }
    "pt-BR" = @{ Include = "brasil|brazil"; Exclude = "" }
    "pt-PT" = @{ Include = "portugu"; Exclude = "brasil|brazil" }
    "fr-FR" = @{ Include = "fran"; Exclude = "canad" }
    "de-DE" = @{ Include = "deutsch|german"; Exclude = "" }
    "it-IT" = @{ Include = "italian"; Exclude = "" }
}

$containerCache = @{}

function Get-RecognizerContainer([string]$tag) {
    if ($containerCache.ContainsKey($tag)) {
        return $containerCache[$tag]
    }
    $container = New-Object Windows.UI.Input.Inking.InkRecognizerContainer
    $pattern = $recognizerPatterns[$tag]
    if ($null -eq $pattern -and $tag.Length -ge 2) {
        $pattern = $recognizerPatterns.GetEnumerator() | Where-Object { $_.Key.StartsWith($tag.Substring(0, 2)) } |
            Select-Object -First 1 -ExpandProperty Value
    }
    if ($null -ne $pattern) {
        $match = $container.GetRecognizers() | Where-Object {
            $_.Name -match $pattern.Include -and ($pattern.Exclude -eq "" -or $_.Name -notmatch $pattern.Exclude)
        } | Select-Object -First 1
        if ($null -ne $match) {
            $container.SetDefaultRecognizer($match)
        } else {
            [Console]::Error.WriteLine("No handwriting recognizer installed for $tag, using the default one")
        }
    }
    $containerCache[$tag] = $container
    return $container
}

$builder = $null
$scale = 96.0 / 72.0   # points -> device independent pixels
$invariant = [System.Globalization.CultureInfo]::InvariantCulture

while ($true) {
    $line = [Console]::In.ReadLine()
    if ($null -eq $line) { break }          # Xournal++ closed the pipe
    if ($line.Trim() -ne "XOURNALPP-INK 1") { continue }

    $tag = $Language
    $strokes = New-Object System.Collections.Generic.List[object]
    $current = $null

    # Read the request until END
    while ($true) {
        $line = [Console]::In.ReadLine()
        if ($null -eq $line) { exit 0 }
        $line = $line.Trim()
        if ($line -eq "END") { break }
        if ($line.StartsWith("LANGUAGE ")) { $tag = $line.Substring(9).Trim(); continue }
        if ($line.StartsWith("STROKES ")) { continue }
        if ($line.StartsWith("POINTS ")) {
            $current = New-Object 'System.Collections.Generic.List[Windows.Foundation.Point]'
            $strokes.Add($current)
            continue
        }
        $parts = $line.Split(" ", [System.StringSplitOptions]::RemoveEmptyEntries)
        if ($parts.Length -ge 2 -and $null -ne $current) {
            $x = [double]::Parse($parts[0], $invariant) * $scale
            $y = [double]::Parse($parts[1], $invariant) * $scale
            $current.Add((New-Object Windows.Foundation.Point($x, $y)))
        }
    }

    if ($startupError) { Write-Answer ("ERR " + $startupError); continue }

    try {
        if ($null -eq $builder) { $builder = New-Object Windows.UI.Input.Inking.InkStrokeBuilder }
        $ink = New-Object Windows.UI.Input.Inking.InkStrokeContainer
        foreach ($points in $strokes) {
            if ($points.Count -eq 0) { continue }
            if ($points.Count -eq 1) { $points.Add($points[0]) }   # a dot needs two points
            $ink.AddStroke($builder.CreateStroke($points))
        }

        $container = Get-RecognizerContainer $tag
        $resultType = [System.Collections.Generic.IReadOnlyList[Windows.UI.Input.Inking.InkRecognitionResult]]
        $results = Wait-Operation ($container.RecognizeAsync($ink, [Windows.UI.Input.Inking.InkRecognitionTarget]::All)) $resultType

        $words = foreach ($r in $results) {
            $candidates = $r.GetTextCandidates()
            if ($candidates.Count -gt 0) { $candidates[0] }
        }
        $text = (@($words) -join " ") -replace "[\r\n]+", " "
        Write-Answer ("OK " + $text)
    } catch {
        $message = $_.Exception.Message
        if ($_.Exception.InnerException) { $message = $_.Exception.InnerException.Message }
        Write-Answer ("ERR " + ($message -replace "[\r\n]+", " "))
    }
}
