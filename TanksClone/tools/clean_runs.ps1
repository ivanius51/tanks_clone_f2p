<#
Removes the files old game runs leave behind: logs, bot traces (.jsonl) and crash dumps (.dmp). Called by build.ps1 and verify.ps1.

Looks at the project folder itself (not its subfolders), dist\ and build\*\bin\. Files younger than -Days stay, and the
tuning labs (tune_labs\) and docs\ are never touched.

Usage: tools\clean_runs.ps1            # older than a day
       tools\clean_runs.ps1 -Days 0    # all of them
#>
param([double]$Days = 1)

$root = Split-Path -Parent $PSScriptRoot
$limit = (Get-Date).AddDays(-$Days)
$files = @(Get-ChildItem -Path $root -File -ErrorAction SilentlyContinue)
foreach ($folder in @(Join-Path $root 'dist') + @(Get-ChildItem (Join-Path $root 'build') -Directory -ErrorAction SilentlyContinue | ForEach-Object { Join-Path $_.FullName 'bin' })) {
	if (Test-Path $folder) { $files += @(Get-ChildItem -Path $folder -File -Recurse -ErrorAction SilentlyContinue) }
}
$old = @($files | Where-Object { @('.log', '.jsonl', '.dmp') -contains $_.Extension -and $_.LastWriteTime -lt $limit })
# a file still open by a running game stays
$old | ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue }
if ($old.Count) { Write-Host "removed $($old.Count) old run file(s) (.log, .jsonl, .dmp)" }
