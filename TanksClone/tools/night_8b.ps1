# Tunes the player tables with the local 8B model (free lane) on lab mortal3, games on the iGPU so the RTX stays free for the model. Stop with Ctrl-C.
Set-Location (Join-Path $PSScriptRoot "..")
$env:TUNE_JOBS = "4"
$env:TUNE_GPU = "igpu"
python tools/tune_loop.py --lab mortal3 --set "1,2,3,4,5,6,7,8,9,10,12,19,20" --iterations 200 --lane rtx --more --fails 3 --until "1,2,3,4,5,6" 2>&1 | Tee-Object -FilePath "tune_labs\mortal3\forever_8b.txt" -Append
