<#
Switches the floor tiles (road, mud, forest, water) of every tileset to one of the A/B/C/D looks for in-game comparison.
  a  chunky 16x16 pixels      b  fine 32x32 + dither      c  fine + dark outlines      d  dense 64x64 texture

Usage: tools\floor_style.ps1 -Style b            splice the road/mud/forest/water frames (colour + normal map, SD + HD) into the committed atlases; nothing else changes
       tools\floor_style.ps1 -Style c -Sheet     only write art_compare\floors_<tileset>.png (no atlas change)
Then start the game (or --test=editor) and look at the floor modifiers; the Resources\ atlases are rewritten, so
`git checkout -- Resources/textures Resources/textures_hd` restores the committed look.
#>
param(
	[Parameter(Mandatory = $true)][ValidateSet('a', 'b', 'c', 'd')][string]$Style,
	[switch]$Sheet
)
. "$PSScriptRoot\..\..\TanksClone\tools\common.ps1"
$script:Root = Split-Path -Parent $PSScriptRoot   # reference_assets
$script:Tools = $PSScriptRoot
$env:TANKS_FLOOR_STYLE = $Style
if ($Sheet) {
	foreach ($set in 'dirt', 'snow', 'desert', 'city', 'field') { Invoke-ToolPython 'floor_compare.py' @($set) }
	return
}
Invoke-ToolPython 'floor_apply.py'
Write-Ok "floor style '$Style' applied to Resources\textures and textures_hd"
