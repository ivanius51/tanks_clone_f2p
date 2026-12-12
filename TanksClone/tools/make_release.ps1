<#
Packs the Clang builds (the ones with SDL gamepad support) into the release archives:
  dist\TanksClone-<version>-win32.zip        dist\Clang_Release, for players
  dist\TanksClone-<version>-test-win32.zip   dist\Clang_Test, with the debug menu and editors

Usage:
  tools\make_release.ps1 -Version 0.3 -Build   # builds CMakeRelease and CMakeTest from scratch, then zips
  tools\make_release.ps1 -Version 0.3          # zips what the last builds put into dist\Clang_*

Needs third_party\SDL2\lib\x86\SDL2.lib and SDL2.dll (not in git, see docs\DESIGN_NOTES.md). Without them CMake
silently builds an XInput-only game, so this script stops instead.
#>
param(
	[string]$Version = (Get-Date -Format 'yyyy.MM.dd'),
	[switch]$Build
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

foreach ($name in 'SDL2.lib', 'SDL2.dll') {
	if (-not (Test-Path (Join-Path $root "third_party\SDL2\lib\x86\$name"))) {
		throw "third_party\SDL2\lib\x86\$name not found: a release must be built with SDL"
	}
}

if ($Build) {
	# A CMake cache configured without the SDL library keeps SDL off even with -Rebuild, so it is deleted.
	foreach ($configuration in 'release', 'test') {
		$cache = Join-Path $root "build\cmake-clang-$configuration\CMakeCache.txt"
		if (Test-Path $cache) { Remove-Item $cache -Force }
	}
	foreach ($configuration in 'CMakeRelease', 'CMakeTest') {
		& (Join-Path $PSScriptRoot 'build.ps1') -Configuration $configuration -Rebuild
	}
}

$packages = @(
	@{ Folder = 'Clang_Release'; Suffix = '' },
	@{ Folder = 'Clang_Test'; Suffix = '-test' }
)

foreach ($package in $packages) {
	$folder = Join-Path $root "dist\$($package.Folder)"
	foreach ($name in 'TanksClone.exe', 'SDL2.dll') {
		if (-not (Test-Path (Join-Path $folder $name))) {
			throw "dist\$($package.Folder)\$name not found: run with -Build"
		}
	}
	$archive = Join-Path $root "dist\TanksClone-$Version$($package.Suffix)-win32.zip"
	if (Test-Path $archive) { Remove-Item $archive -Force }
	Compress-Archive -Path (Join-Path $folder '*') -DestinationPath $archive
	Write-Host "release archive: $archive"
}
