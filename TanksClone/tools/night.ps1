# Overnight tuning in a visible terminal: the sweep (no model, free) on lab mortal3, 4 games at once, on the stable level set.
# Stop with Ctrl-C. Results: tune_labs\mortal3\forever.txt (KEPT lines) and TUNING_LOG.md.
Set-Location (Join-Path $PSScriptRoot "..")
if (-not (Test-Path "tune_labs\mortal3\history.json")) {
	Copy-Item "tune_labs\base\ai\*.json" "tune_labs\mortal3\ai\" -Force
}
$env:TUNE_JOBS = "4"
$env:LANE = "sweep"
$env:EXTRA = "--iterations 400"
while ($true) {
	python tools/tune_loop.py --lab mortal3 --set "1,2,3,4,5,6,7,8,9,10,12,19,20" --iterations 400 --lane sweep --fails 3 --until "1,2,3,4,5,6" 2>&1 | Tee-Object -FilePath "tune_labs\mortal3\forever.txt" -Append
	if (Select-String -Path "tune_labs\mortal3\forever.txt" -Pattern "sweep finished|until reached" -Quiet) { break }
	Start-Sleep -Seconds 5
}
