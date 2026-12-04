# Tunes the ENEMY brain on level 1 against the fixed player bot (lab enemy1): sweep, no model. Stop with Ctrl-C.
Set-Location (Join-Path $PSScriptRoot "..")
$env:TUNE_JOBS = "1"
python tools/tune_loop.py --lab enemy1 --set "1" --iterations 400 --lane sweep --fails 3 2>&1 | Tee-Object -FilePath "tune_labs\enemy1\forever.txt" -Append
