# Swift vs base at reasoning effort xhigh, next to a game (2026-12-12). Rounds of base + Swift, each round its own run
# (fresh server launches), until -Rounds is reached or runs\STOP-XHIGH exists (checked between scenarios).
param([int]$Rounds = 4)
$ErrorActionPreference = "Continue"
Set-Location $PSScriptRoot
$stamp = Get-Date -Format "yyyy-MM-dd_HHmm"; $log = "runs\xhigh-$stamp.log"
function Log($m) { $l = "$(Get-Date -Format HH:mm:ss) $m"; Write-Host $l; Add-Content $log $l }
for ($r = 1; $r -le $Rounds; $r++) {
  $name = "xhigh-gm-$stamp-r$r"; $first = $true
  foreach ($id in @("seppia.df2.ud.qxhigh-gm", "seppia.df2.swift.qxhigh-gm")) {
    if (Test-Path "runs\STOP-XHIGH") { Log "stop file found"; exit 0 }
    $a = if ($first) { @("run", "qwen4", "-o", $id, "--name", $name, "--allow-busy", "--note", "xhigh follow-up next to a game; quality only") } else { @("run", "qwen4", "-o", $id, "--resume", $name, "--allow-busy") }
    $first = $false
    Log "> python bench.py $($a -join ' ')"
    & python bench.py @a 2>&1 | ForEach-Object { "$_" } | Tee-Object -Append -FilePath $log | Out-Host
    Log "exit $LASTEXITCODE"
  }
}
Log "done"
