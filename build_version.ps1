param([string]$ProjectDir)

$ProjectDir = $ProjectDir.Trim('"')
if ([string]::IsNullOrWhiteSpace($ProjectDir)) {
    $ProjectDir = $PSScriptRoot
}

$date = Get-Date
$stamp = $date.ToString("yyyy.MM.dd")
$dayKey = $date.ToString("yyyyMMdd")
$counterFile = Join-Path $ProjectDir "build_count.txt"
$headerFile = Join-Path $ProjectDir "version.h"

$count = 0
if (Test-Path -LiteralPath $counterFile) {
    $lines = Get-Content -LiteralPath $counterFile
    if ($lines.Count -ge 1 -and $lines[0] -eq $dayKey) {
        $count = [int]$lines[1]
    }
}
$count++
Set-Content -LiteralPath $counterFile -Value @($dayKey, $count) -Encoding ASCII

$version = "V$stamp.$count"
$content = "#pragma once`n#define PLUGIN_VERSION_TEXT L`"$version`"`n"
Set-Content -LiteralPath $headerFile -Value $content -Encoding UTF8
Write-Output "Build version: $version"
