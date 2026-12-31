param([string]$Toolchain='D:\Program Files\msys64\ucrt64\bin',
      [string]$GameDLL='E:\SteamLibrary\steamapps\common\EARTH DEFENSE FORCE 6\EDF.dll',
      [string]$Python='python.exe')
$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
$game=(Resolve-Path -LiteralPath $GameDLL).Path
if($PSScriptRoot.StartsWith((Split-Path -LiteralPath $game)+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Run outside the game directory'}
if((Get-FileHash -LiteralPath $game).Hash -ne '0D5092393A1B9D8F1B75B0C93D8A8F65615A36A92C46E40349C2B66C733D0916'){throw 'Unsupported game image'}
$bin='Mods/Plugins/EDF6CrowdPose.dll'
$hash=(Get-FileHash -LiteralPath $bin).Hash
$tc=(Resolve-Path -LiteralPath $Toolchain).Path
$env:Path="$tc;$env:Path"
New-Item -ItemType Directory -Force -Path build,evidence | Out-Null
foreach($test in 'watch099','actor099','physics099'){
    & $Python -B "tests/$test.py" --game $game --toolchain $tc
    if($LASTEXITCODE){throw "Failed $test"}
}
Copy-Item -LiteralPath build/actor099/actor099-proof.txt -Destination evidence -Force
Copy-Item -LiteralPath build/physics099/proof.txt -Destination evidence/physics099-proof.txt -Force
& "$tc/g++.exe" -std=c++20 -O3 -ffp-contract=off -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-variable -static -m64 -mavx '-Wl,--no-insert-timestamp,--dynamicbase,--nxcompat' tests/sweep099.cpp -o build/sweep099.exe
if($LASTEXITCODE){throw 'Failed compiling sweep099'}
& ./build/sweep099.exe | Set-Content -LiteralPath build/sweep099.csv -Encoding ascii
if($LASTEXITCODE){throw 'Failed sweep099'}
& $Python -B tests/check_099.py
if($LASTEXITCODE){throw 'Failed new counters'}
if((Get-FileHash -LiteralPath $bin).Hash -ne $hash){throw 'Binary changed'}
"PASS 0.9.9 $hash"
