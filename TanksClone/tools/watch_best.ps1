# Shows the bot with the best tables of the last fast check on campaign levels 1-7: a light GDI window at x2 speed,
# a random game each time (normal difficulty). Close a window to go to the next level; Ctrl-C here stops.
param([int]$From = 1, [int]$To = 7)
$exe = Join-Path $PSScriptRoot "..\tune_labs\quick\game\TanksCloneView.exe"
foreach ($level in $From..$To) {
	$seed = Get-Random -Minimum 1 -Maximum 1000000
	Write-Host "level $level seed $seed"
	Start-Process -FilePath $exe -ArgumentList "--sim=$level", "--sim-gdi=2", "--sim-seconds=300", "--sim-seed=$seed" -Wait
}
