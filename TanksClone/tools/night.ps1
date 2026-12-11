# Sweep (no model, free) on lab mortal3 with the engine-free runner: every level with 12 seeds, 12 games at once. Stop with Ctrl-C.
# Results: tune_labs\mortal3\forever.txt (KEPT lines), best\ (a folder per kept change), TUNING_LOG.md.
Set-Location (Join-Path $PSScriptRoot "..")
$env:TUNE_JOBS = "12"
$env:TUNE_SEEDS = "12"
while ($true) {
	python tools/tune_loop.py --lab mortal3 --set "1,2,3,4,5,6,7,8,9,10,12,19,20" --iterations 2000 --lane sweep --fails 3 --until "1,2,3,4,5,6" 2>&1 | Tee-Object -FilePath "tune_labs\mortal3\forever.txt" -Append
	if (Select-String -Path "tune_labs\mortal3\forever.txt" -Pattern "sweep finished|until reached" -Quiet) { break }
	Start-Sleep -Seconds 5
}
