<#
Removes the files game runs leave behind, so what is there after a script finishes comes from that script's own run:
logs (.log, .err), bot traces (.jsonl), crash dumps (.dmp), active_test.txt, test_report*.txt.

Looks at the project folder and Resources\ (not their subfolders), dist\ and build\*\bin\ (recursively, so the
Resources copies there too). The tuning labs (tune_labs\) and docs\ are never touched. A file still open by a running
game stays. Called by build.ps1 and verify.ps1; they remove everything.

Usage: tools\clean_runs.ps1            # everything
       tools\clean_runs.ps1 -Days 1    # only files older than a day
#>
param([double]$Days = 0)

$root = Split-Path -Parent $PSScriptRoot
$limit = (Get-Date).AddDays(-$Days)
$files = @(Get-ChildItem -Path $root -File -ErrorAction SilentlyContinue)
$files += @(Get-ChildItem -Path (Join-Path $root 'Resources') -File -ErrorAction SilentlyContinue)
foreach ($folder in @(Join-Path $root 'dist') + @(Get-ChildItem (Join-Path $root 'build') -Directory -ErrorAction SilentlyContinue | ForEach-Object { Join-Path $_.FullName 'bin' })) {
	if (Test-Path $folder) { $files += @(Get-ChildItem -Path $folder -File -Recurse -ErrorAction SilentlyContinue) }
}
$old = @($files | Where-Object {
	(@('.log', '.err', '.jsonl', '.dmp') -contains $_.Extension -or $_.Name -eq 'active_test.txt' -or $_.Name -like 'test_report*.txt') -and $_.LastWriteTime -lt $limit
})
$removed = 0
foreach ($file in $old) {
	Remove-Item -LiteralPath $file.FullName -Force -ErrorAction SilentlyContinue
	if (-not (Test-Path -LiteralPath $file.FullName)) { $removed++ }
}
if ($removed) { Write-Host "removed $removed old run file(s)" }
