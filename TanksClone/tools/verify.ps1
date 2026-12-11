param(
    [string]$TestMode = "unit",  # unit, short, menu, editor, benchmark, simbench, campaign, audio, crash, none
    [int]$MaxTime = 30,
    [switch]$Reconfigure,
    [switch]$SkipFormat,
    [string]$ExtraArgs = "",
    [switch]$FullVisuals,  # real sprites and effects; by default runs use plain size-only visuals (--headless-visuals)
    [switch]$Visible  # no --background: the window comes to the front, to watch a run
)

$ErrorActionPreference = "Stop"
$ProjectDir = Split-Path -Parent $PSScriptRoot
& "$PSScriptRoot\clean_runs.ps1"
python "$PSScriptRoot\check_engine_free.py"
if ($LASTEXITCODE -ne 0) { throw "an engine independent layer names the engine" }
python "$PSScriptRoot\gen_frame_sizes.py" --check
if ($LASTEXITCODE -ne 0) { throw "frame_sizes.json is out of date" }
Push-Location $ProjectDir

try
{
    # 1. Stop running game instance so linker isn't locked
    # Only this checkout's own game: other worktrees and sessions run theirs at the same time, and killing them by
    # name ended their test runs with exit -1 (it looked like a crash) and closed the game the user was playing.
    $ownRoot = (Resolve-Path $ProjectDir).Path
    Get-Process -Name "TanksClone" -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -and $_.Path.StartsWith($ownRoot, [System.StringComparison]::OrdinalIgnoreCase) } |
        Stop-Process -Force

    # Native commands write progress/warnings to stderr; check $LASTEXITCODE instead of terminating on stderr
    $ErrorActionPreference = "Continue"

    # 2. Sync .vcxproj and .vcxproj.filters
    $syncOut = & python "tools\sync_vcxproj.py" 2>&1
    if ($LASTEXITCODE -ne 0)
    {
        $syncOut | ForEach-Object {
            Write-Host $_
        }
        exit $LASTEXITCODE
    }
    Write-Host "[1/4] $syncOut"

    # 3. Format changed C++ files in Classes/
    if (-not $SkipFormat)
    {
        $clangFormat = "C:\Program Files\LLVM\bin\clang-format.exe"
        $changed = & git -C .. status --porcelain -- "TanksClone/Classes" 2>$null | ForEach-Object {
            $line = "$_".Trim()
            if ($line.Length -gt 3)
            {
                $rel = $line.Substring(2).Trim().Trim('"')
                if ($rel -match '^TanksClone/Classes/.*\.(h|hpp|inl|c|cc|cpp)$')
                {
                    $rel.Substring("TanksClone/".Length)
                }
            }
        } | Where-Object {
            Test-Path $_
        }

        if ($changed)
        {
            if (Test-Path $clangFormat)
            {
                & $clangFormat -style=file -i $changed
            }
            if (Test-Path "tools\strip_paren_spaces.py")
            {
                & python "tools\strip_paren_spaces.py" $changed | Out-Null
            }
            Write-Host "[2/4] Formatted $($changed.Count) changed file(s)"
        }
        else
        {
            Write-Host "[2/4] Format: no changed C++ files"
        }
    }

    # 4. Build CMake Clang Test via tools\build.ps1 (initializes VS x86 env + Ninja + copies to dist\Clang_Test\)
    $bOut = @()
    & powershell -NoProfile -ExecutionPolicy Bypass -File "tools\build.ps1" -Configuration CMakeTest 2>&1 | ForEach-Object {
        $line = "$_"
        $bOut += $line
        if ($line -match '^\[\d+/\d+\]|:\s*(error|fatal error):|FAILED:|ninja: error:')
        {
            Write-Host $line
        }
    }

    if ($LASTEXITCODE -ne 0)
    {
        $errors = $bOut | Select-String -Pattern ":\s*(error|fatal error):|FAILED:|ninja: error:"
        if (-not $errors)
        {
            $bOut | Select-Object -Last 30 | ForEach-Object {
                Write-Host $_
            }
        }
        exit $LASTEXITCODE
    }

    Write-Host "[3/4] Build (CMakeTest) OK"

    # 5. Run Tests
    if ($TestMode -eq "none")
    {
        Write-Host "[4/4] Tests skipped"
        exit 0
    }

    $exePath = "build\cmake-clang-test\bin\TanksClone\TanksClone.exe"
    $testArg = if ($TestMode -eq "short")
    {
        "--test"
    }
    else
    {
        "--test=$TestMode"
    }
    $logFile = Join-Path $env:TEMP "tanks_verify_test.log"
    if (Test-Path $logFile)
    {
        Remove-Item $logFile -Force
    }

    $testTimer = [System.Diagnostics.Stopwatch]::StartNew()
    $proc = Start-Process -FilePath $exePath `
        -ArgumentList (@($testArg) + $(if ($Visible) { @() } else { @("--background") }) + @("--max-time=$MaxTime") + $(if ($FullVisuals) { @() } else { @("--headless-visuals") }) + @($ExtraArgs -split " " | Where-Object { $_ })) `
        -RedirectStandardOutput $logFile `
        -RedirectStandardError "$logFile.err" `
        -PassThru -Wait

    $testTimer.Stop()
    Write-Host ("Test run took {0:N1} s" -f $testTimer.Elapsed.TotalSeconds)
    if ($proc.ExitCode -ne 0)
    {
        Write-Host "[4/4] TEST FAILED ($testArg, exit $($proc.ExitCode)):"

        $exeDir = Split-Path -Parent $exePath
        $reportCandidates = @(
            "test_report.txt",
            (Join-Path $exeDir "test_report.txt")
        ) | Where-Object { Test-Path $_ }

        $targetFile = if ($reportCandidates.Count -gt 0) {
            @($reportCandidates)[0]
        } elseif (Test-Path $logFile) {
            $logFile
        } else {
            $null
        }

        if ($targetFile)
        {
            $matchesCrash = Select-String -Path $targetFile -Pattern "CRASH:" -Context 0,15
            $matchesFail = Select-String -Path $targetFile -Pattern "\[FAIL\]" -Context 0,3
            if ($matchesCrash)
            {
                $matchesCrash | ForEach-Object {
                    $_.Line
                    $_.Context.PostContext
                }
            }
            if ($matchesFail)
            {
                $matchesFail | ForEach-Object {
                    $_.Line
                    $_.Context.PostContext
                }
            }
            if (-not $matchesCrash -and -not $matchesFail)
            {
                Get-Content $targetFile -Tail 30
            }
        }
        if (Test-Path "$logFile.err")
        {
            $errOut = Get-Content "$logFile.err"
            if ($errOut) { $errOut }
        }

        if ($matches)
        {
            if (($matches | Where-Object { $_.Line -match 'CRASH:' }) -and (Test-Path $logFile))
            {
                Write-Host "Last test before crash:"
                Get-Content $logFile -Tail 15
            }
            $matches | ForEach-Object {
                $_.Line
                $_.Context.PostContext
            }
        }

        if (Test-Path "active_test.txt")
        {
            Write-Host "Active test at crash: $(Get-Content 'active_test.txt')"
        }

        exit $proc.ExitCode
    }

    Write-Host "[4/4] Tests ($testArg) PASSED"
    exit 0
}
finally
{
    Pop-Location
}
