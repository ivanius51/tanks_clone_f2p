param(
    [string]$TestMode = "unit",  # unit, short, menu, editor, benchmark, simbench, campaign, audio, crash, none
    [int]$MaxTime = 30,
    [switch]$Reconfigure,
    [switch]$SkipFormat
)

$ErrorActionPreference = "Stop"
$ProjectDir = Split-Path -Parent $PSScriptRoot
Push-Location $ProjectDir

try {
    # 1. Stop running game instance so linker isn't locked
    Get-Process -Name "TanksClone" -ErrorAction SilentlyContinue | Stop-Process -Force

    # Native commands write progress/warnings to stderr; check $LASTEXITCODE instead of terminating on stderr
    $ErrorActionPreference = "Continue"

    # 2. Sync .vcxproj and .vcxproj.filters
    $syncOut = & python "tools\sync_vcxproj.py" 2>&1
    if ($LASTEXITCODE -ne 0) {
        $syncOut | ForEach-Object { Write-Host $_ }
        exit $LASTEXITCODE
    }
    Write-Host "[1/4] $syncOut"

    # 3. Format changed C++ files in Classes/
    if (-not $SkipFormat) {
        $clangFormat = "C:\Program Files\LLVM\bin\clang-format.exe"
        $changed = & git -C .. status --porcelain -- "TanksClone/Classes" 2>$null | ForEach-Object {
            $line = "$_".Trim()
            if ($line.Length -gt 3) {
                $rel = $line.Substring(2).Trim().Trim('"')
                if ($rel -match '^TanksClone/Classes/.*\.(h|hpp|inl|c|cc|cpp)$') {
                    $rel.Substring("TanksClone/".Length)
                }
            }
        } | Where-Object { Test-Path $_ }

        if ($changed) {
            if (Test-Path $clangFormat) {
                & $clangFormat -style=file -i $changed
            }
            if (Test-Path "tools\strip_paren_spaces.py") {
                & python "tools\strip_paren_spaces.py" $changed | Out-Null
            }
            Write-Host "[2/4] Formatted $($changed.Count) changed file(s)"
        } else {
            Write-Host "[2/4] Format: no changed C++ files"
        }
    }

    # 4. Build CMake Clang Test preset
    $cmake = "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    if (-not (Test-Path $cmake)) { $cmake = "cmake" }

    if ($Reconfigure -or -not (Test-Path "build\cmake-clang-test\build.ninja")) {
        $cfgOut = & $cmake --preset clang-win32-test 2>&1
        if ($LASTEXITCODE -ne 0) {
            $cfgOut | Select-Object -Last 30 | ForEach-Object { Write-Host $_ }
            exit $LASTEXITCODE
        }
    }

    $bOut = & $cmake --build --preset clang-win32-test 2>&1
    if ($LASTEXITCODE -ne 0) {
        $bOut | Select-Object -Last 30 | ForEach-Object { Write-Host $_ }
        exit $LASTEXITCODE
    }
    Write-Host "[3/4] Build (clang-win32-test) OK"

    # 5. Run Tests
    if ($TestMode -eq "none") {
        Write-Host "[4/4] Tests skipped"
        exit 0
    }

    $exePath = "build\cmake-clang-test\bin\TanksClone\TanksClone.exe"
    $testArg = if ($TestMode -eq "short") { "--test" } else { "--test=$TestMode" }
    $logFile = Join-Path $env:TEMP "tanks_verify_test.log"
    if (Test-Path $logFile) { Remove-Item $logFile -Force }

    $proc = Start-Process -FilePath $exePath `
        -ArgumentList $testArg, "--background", "--max-time=$MaxTime" `
        -RedirectStandardOutput $logFile `
        -RedirectStandardError "$logFile.err" `
        -PassThru -Wait

    if ($proc.ExitCode -ne 0) {
        Write-Host "[4/4] TEST FAILED ($testArg, exit $($proc.ExitCode)):"
        if (Test-Path $logFile) { Get-Content $logFile -Tail 30 }
        if (Test-Path "test_report.txt") { Get-Content "test_report.txt" -Tail 20 }
        exit $proc.ExitCode
    }

    Write-Host "[4/4] Tests ($testArg) PASSED"
    exit 0
}
finally {
    Pop-Location
}
