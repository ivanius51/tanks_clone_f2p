<#
Formats the changed (modified and new) C++ files under Classes\ with clang-format and strip_paren_spaces.py.
Called by verify.ps1 and the "Format changed files" task.
#>
$ProjectDir = Split-Path -Parent $PSScriptRoot
$clangFormat = "C:\Program Files\LLVM\bin\clang-format.exe"
Push-Location $ProjectDir
try
{
    $changed = @(& git -C .. status --porcelain --untracked-files=all -- "TanksClone/Classes" 2>$null | ForEach-Object {
        $line = "$_".Trim()
        if ($line.Length -gt 3)
        {
            $rel = $line.Substring(2).Trim().Trim('"')
            if ($rel -match '^TanksClone/Classes/.*\.(h|hpp|inl|c|cc|cpp)$')
            {
                $rel.Substring("TanksClone/".Length)
            }
        }
    } | Where-Object { Test-Path $_ })

    if (-not $changed)
    {
        Write-Output "Format: no changed C++ files"
        return
    }
    if (Test-Path $clangFormat)
    {
        & $clangFormat -style=file -i $changed
    }
    & python "tools\strip_paren_spaces.py" $changed | Out-Null
    Write-Output "Formatted $($changed.Count) changed file(s)"
}
finally
{
    Pop-Location
}
