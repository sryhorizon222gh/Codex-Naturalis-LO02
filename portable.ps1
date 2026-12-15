$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$n = 'Canopy-Transects-V1.2-beta.1-win64'
& "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /platform:x64 /optimize+ /reference:System.IO.Compression.dll /reference:System.IO.Compression.FileSystem.dll "/resource:dist\$n.zip,game.zip" "/out:dist\$n.exe" Portable.cs
if ($LASTEXITCODE) { throw 'Compilation failed' }
Get-FileHash "dist\$n.exe","dist\$n.zip" | ForEach-Object { $_.Hash.ToLower() + '  ' + (Split-Path $_.Path -Leaf) } | Set-Content dist/SHA256SUMS.txt -Encoding ascii
