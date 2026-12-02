param(
	[string]$UnitTestsPath = "Classes/tests/UnitTests.cpp",
	[string]$OutDir = "Classes/tests/unit"
)

$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$Lines = Get-Content -Path $UnitTestsPath
$AllText = $Lines -join "`n"

# Extract the top #include block from UnitTests.cpp so every split file compiles immediately
$IncludeBlock = ($Lines | Where-Object { $_ -match '^\s*#include\b' -and $_ -notmatch 'UnitTests\.h' -and $_ -notmatch 'UnitTestHelpers\.h' }) -join "`n"

# Match every: void Add<Name>Tests(TestSuite& InSuite) { ... }
$Pattern = '(?m)^\s*void\s+(Add([A-Za-z0-9_]+)Tests)\s*\(\s*TestSuite&\s+InSuite\s*\)'
$Matches = [regex]::Matches($AllText, $Pattern)

$CreatedFiles = @()

foreach ($Match in $Matches)
{
	$FuncName = $Match.Groups[1].Value          # e.g. AddStatsTests
	$BaseName = $Match.Groups[2].Value + "Tests" # e.g. StatsTests

	# Walk braces from the opening '{' after the signature to find the exact closing '}'
	$BraceStart = $AllText.IndexOf('{', $Match.Index + $Match.Length)
	if ($BraceStart -lt 0) { continue }

	$Depth = 0
	$EndIndex = -1
	for ($i = $BraceStart; $i -lt $AllText.Length; $i++)
	{
		$Ch = $AllText[$i]
		if ($Ch -eq '{') { $Depth++ }
		elseif ($Ch -eq '}')
		{
			$Depth--
			if ($Depth -eq 0)
			{
				$EndIndex = $i
				break
			}
		}
	}

	if ($EndIndex -lt 0)
	{
		Write-Warning "Could not find closing brace for $FuncName"
		continue
	}

	$Body = $AllText.Substring($BraceStart, $EndIndex - $BraceStart + 1)

	# 1. Generate <BaseName>.h
	$HeaderContent = @"
#pragma once

namespace game::tests
{
class TestSuite;

void $FuncName(TestSuite& InSuite);
} // namespace game::tests
"@
	$HeaderPath = Join-Path $OutDir "$BaseName.h"
	Set-Content -Path $HeaderPath -Value $HeaderContent -Encoding UTF8

	# 2. Generate <BaseName>.cpp
	$CppContent = @"
#include "tests/unit/$BaseName.h"
#include "tests/unit/engine/UnitTestHelpers.h"

$IncludeBlock

namespace game::tests
{
void $FuncName(TestSuite& InSuite)
$Body
} // namespace game::tests
"@
	$CppPath = Join-Path $OutDir "$BaseName.cpp"
	Set-Content -Path $CppPath -Value $CppContent -Encoding UTF8

	$CreatedFiles += $BaseName
	Write-Host "Generated $BaseName.h / $BaseName.cpp"
}

Write-Host "`n--- Paste into UnitTests.cpp ---"
foreach ($Name in $CreatedFiles)
{
	Write-Host "#include `"tests/unit/$Name.h`""
}
Write-Host ""
foreach ($Name in $CreatedFiles)
{
	Write-Host "`tAdd$Name(Suite);"
}
