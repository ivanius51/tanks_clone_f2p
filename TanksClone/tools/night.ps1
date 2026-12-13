# Overnight sweep (no model, free): one lab per difficulty, 2 hours each, every level with 12 seeds, 12 games at once. Stop with Ctrl-C.
# Score: games won, then health kept plus damage dealt. Results: tune_labs\player_<difficulty>\forever.txt (KEPT lines), best\ (a folder per kept change).
Set-Location (Join-Path $PSScriptRoot "..")
$env:TUNE_JOBS = "12"
$env:TUNE_SEEDS = "12"
$env:TUNE_SIM_DEBUG = "0"
foreach ($difficulty in "easy", "normal", "hard", "nightmare") {
	$lab = "player_$difficulty"
	if (-not (Test-Path "tune_labs\$lab")) {
		python tools/tune_lab.py create $lab --mortal --no-time-limit
		Copy-Item "tune_labs\mortal3\ai\*.json" "tune_labs\$lab\ai" -Force
	}
	$env:TUNE_DIFFICULTY = $difficulty
	python tools/tune_loop.py --lab $lab --set "1,2,3,4,5,6,7,8,9,10,12,19,20" --iterations 100000 --lane sweep --minutes 120 2>&1 | Tee-Object -FilePath "tune_labs\$lab\forever.txt" -Append
}
