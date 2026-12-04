# Runs the bot test scenarios: levels in a visible window or in the background, fair (mortal) or invulnerable player, in a lab or on the project build.
# Usage (also from the menu, category 7):
#   bot_scenarios.ps1 -Action Visible    -Levels 1,2,3 [-Lab mortal3] [-Speed 2] [-Invulnerable]   a window per level, one after another, result lines at the end
#   bot_scenarios.ps1 -Action Background -Levels 1,2,3 [-Lab mortal3] [-Jobs 4] [-Gpu igpu]          fixed steps per frame, no window, several games at once
#   bot_scenarios.ps1 -Action Sweep      -Lab mortal3                                                every weight and bias at low/mid/high, no model
#   bot_scenarios.ps1 -Action EnemySweep [-Lab enemy1]                                               tunes the ENEMY brain against the fixed player bot
#   bot_scenarios.ps1 -Action Status     [-Lab mortal3]                                              best snapshot and the last lines of the lab log
#   bot_scenarios.ps1 -Action Stop                                                                   stops every tuning loop and game it started
param(
	[Parameter(Mandatory)][ValidateSet('Visible', 'Background', 'Sweep', 'EnemySweep', 'Status', 'Stop')][string]$Action,
	[int[]]$Levels = @(1, 2, 3, 4, 5, 6),
	[string]$Lab = '',
	[int]$Speed = 2,
	[int]$Jobs = 4,
	[int]$MaxTime = 300,
	[ValidateSet('', 'igpu', 'rtx')][string]$Gpu = '',
	[switch]$Invulnerable
)

$root = Split-Path $PSScriptRoot -Parent
Set-Location $root

function Get-GameFolder {
	if ($Lab) { return Join-Path $root "tune_labs\$Lab\game" }
	return Join-Path $root 'build\cmake-clang-test\bin\TanksClone'
}

function Get-LevelPattern([int]$Level) {
	if ($Level -le 7) { return "campaign/level_$Level.json" }
	return 'generated/gen_{0:00}.json' -f ($Level - 7)
}

switch ($Action) {
	'Visible' {
		$game = Get-GameFolder
		$extra = if ($Invulnerable) { @() } else { @('--mortal', '--no-time-limit') }
		foreach ($level in $Levels) {
			Write-Host "== level $level (window, x$Speed, $(if ($Invulnerable) { 'invulnerable' } else { 'fair player' }))" -ForegroundColor Cyan
			Push-Location $game
			$lines = & .\TanksClone.exe --test=campaign "--test-only=$(Get-LevelPattern $level)" @extra "--test-speed=$Speed" "--max-time=$MaxTime" 2>&1 | Select-String 'LOST|WON|TIMEOUT|took|fired'
			Pop-Location
			$lines | ForEach-Object { Write-Host $_.Line.Trim() }
		}
	}
	'Background' {
		$env:TUNE_JOBS = "$Jobs"
		if ($Gpu) { $env:TUNE_GPU = $Gpu }
		$labArgs = if ($Lab) { @('--lab', $Lab) } else { @() }
		python tools/tune_run.py --levels ($Levels -join ',') --max-time $MaxTime @labArgs
	}
	'Sweep' {
		if (-not $Lab) { $Lab = 'mortal3' }
		$env:TUNE_JOBS = "$Jobs"
		if ($Gpu) { $env:TUNE_GPU = $Gpu }
		python tools/tune_loop.py --lab $Lab --set ($Levels -join ',') --iterations 400 --lane sweep --fails 3
	}
	'EnemySweep' {
		if (-not $Lab) { $Lab = 'enemy1' }
		$env:TUNE_JOBS = '1'
		$env:TUNE_GPU = if ($Gpu) { $Gpu } else { 'igpu' }
		python tools/tune_loop.py --lab $Lab --set '1' --iterations 400 --lane sweep --fails 3
	}
	'Status' {
		if (-not $Lab) { $Lab = 'mortal3' }
		$labDir = Join-Path $root "tune_labs\$Lab"
		Get-ChildItem (Join-Path $labDir 'best') -Directory -ErrorAction SilentlyContinue | Select-Object Name, LastWriteTime
		$log = Join-Path $labDir 'forever.txt'
		if (Test-Path $log) { Get-Content $log -Tail 12 }
	}
	'Stop' {
		Get-CimInstance Win32_Process | Where-Object { $_.CommandLine -match 'tune_forever|tune_loop|tune_run|night' -and $_.ProcessId -ne $PID } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force }
		Get-Process TanksClone -ErrorAction SilentlyContinue | Stop-Process -Force
		Write-Host 'stopped'
	}
}
