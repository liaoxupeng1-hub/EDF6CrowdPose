param([string]$Toolchain='D:\Program Files\msys64\ucrt64\bin',[string]$GameDLL='E:\SteamLibrary\steamapps\common\EARTH DEFENSE FORCE 6\EDF.dll')
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
if((Get-FileHash -LiteralPath $GameDLL).Hash -ne '0D5092393A1B9D8F1B75B0C93D8A8F65615A36A92C46E40349C2B66C733D0916'){throw 'wrong game build'}
$env:Path="$Toolchain;$env:Path"
New-Item -ItemType Directory -Force build,Mods/Plugins|Out-Null
$flags=@('-std=c++20','-O3','-ffp-contract=off','-Wall','-Wextra','-Werror','-static','-m64','-Wl,--no-insert-timestamp,--dynamicbase,--nxcompat')
$dll='Mods/Plugins/EDF6CrowdPose.dll'
& "$Toolchain\g++.exe" @flags -shared src/plugin.cpp -o $dll
if($LASTEXITCODE){throw 'compile plugin'}
Copy-Item $dll build/smoke.dll -Force
"[CrowdPose]`r`nEnabled=0"|Set-Content build/smoke.ini -Encoding ascii
& "$Toolchain\g++.exe" @flags -municode tests/test.cpp -o build/test.exe
if($LASTEXITCODE){throw 'compile tests'}
& ./build/test.exe $GameDLL | Tee-Object validation.txt
if($LASTEXITCODE){throw "tests failed $LASTEXITCODE"}
foreach($mode in 'production','no-box','legacy','collision','ant-conflict','targets-conflict','batch-conflict','gather-conflict','witness'){
    Copy-Item Mods/Plugins/EDF6CrowdPose.ini build/smoke.ini -Force
    if($mode -eq 'witness'){$start=@(Get-Content -LiteralPath build/smoke.log -ErrorAction SilentlyContinue).Count}
    & ./build/test.exe $GameDLL $mode | Tee-Object validation.txt -Append
    if($LASTEXITCODE){throw "release tests $mode failed $LASTEXITCODE"}
}
$log=Get-Content build/smoke.log | Select-Object -Skip $start
foreach($key in 'USED EnemyPose','USED ProxyWide parts=','USED ProxyWideTail remainder=','USED CrowdJobs animation','USED CrowdJobs scene'){
    if(@($log | Select-String -SimpleMatch $key).Count -ne 1){throw "bad witness count for $key"}
}
$log|Tee-Object validation.txt -Append
Copy-Item Mods/Plugins/EDF6CrowdPose.ini build/smoke.ini -Force
& "$Toolchain\g++.exe" @flags -municode tests/mixed.cpp -o build/mixed.exe
if($LASTEXITCODE){throw 'compile mixed workload'}
& ./build/mixed.exe $GameDLL | Tee-Object mixed.txt
if($LASTEXITCODE){throw "mixed workload failed $LASTEXITCODE"}
& "$Toolchain\g++.exe" @flags -municode tests/contact.cpp -o build/contact.exe
if($LASTEXITCODE){throw 'compile ant tests'}
& ./build/contact.exe $GameDLL | Tee-Object contact.txt
if($LASTEXITCODE){throw "ant comparison failed $LASTEXITCODE"}
Copy-Item Mods/Plugins/EDF6CrowdPose.ini build/smoke.ini -Force
$start=@(Get-Content -LiteralPath build/smoke.log -ErrorAction SilentlyContinue).Count
(Get-Content build/smoke.ini -Raw).Replace('Logging=0','Logging=1').Replace('AntSample=0','AntSample=1') | Set-Content build/smoke.ini -Encoding ascii
& ./build/contact.exe $GameDLL sample | Tee-Object contact.txt -Append
if($LASTEXITCODE){throw "ant sample failed $LASTEXITCODE"}
$log=Get-Content build/smoke.log|Select-Object -Skip $start
foreach($key in 'USED AntContact','ANT tid=','ANT STEP','bin=0','bin=1','bin=2'){
    if(!($log|Select-String -SimpleMatch $key)){throw "missing contact witness $key"}
}
$log | Tee-Object contact.txt -Append
Copy-Item profiles/Test/EDF6CrowdPose.ini build/smoke.ini -Force
$start=@(Get-Content build/smoke.log).Count
& ./build/contact.exe $GameDLL split | Tee-Object contact.txt -Append
if($LASTEXITCODE){throw 'controller split'}
$log=Get-Content build/smoke.log|Select-Object -Skip $start
if(!($log|Select-String '^ANT_COST .*quiet=[1-9]\d*,\d+ contact=[1-9]\d*,\d+')){throw 'missing controller split'}
if(!($log|Select-String 'steps=12544 queries=8448 ')){throw 'wrong controller split'}
$log | Tee-Object contact.txt -Append
Copy-Item Mods/Plugins/EDF6CrowdPose.ini build/smoke.ini -Force
$start=@(Get-Content -LiteralPath build/smoke.log -ErrorAction SilentlyContinue).Count
foreach($name in 'target','batch','gather'){
    & "$Toolchain\g++.exe" @flags -Wno-unused-function -municode "tests/$name.cpp" -o "build/$name.exe"
    if($LASTEXITCODE){throw "compile failed $name"}
    (Get-Content Mods/Plugins/EDF6CrowdPose.ini -Raw).Replace('Logging=0','Logging=1') | Set-Content build/smoke.ini -Encoding ascii
    & "./build/$name.exe" $GameDLL | Tee-Object "$name.txt"
    if($LASTEXITCODE){throw "$name failed $LASTEXITCODE"}
}
(Get-Content Mods/Plugins/EDF6CrowdPose.ini -Raw).Replace('Logging=0','Logging=1').Replace('AntCompare=0','AntCompare=1') | Set-Content build/smoke.ini -Encoding ascii
& ./build/gather.exe $GameDLL sample | Tee-Object gather.txt -Append
if($LASTEXITCODE){throw "AntCompare failed $LASTEXITCODE"}
$log=Get-Content build/smoke.log|Select-Object -Skip $start
foreach($key in 'USED StepTargets built','USED StepTargets reused','USED AntBatch','USED AntGather','GATHER tid=','PIPE tid=','bin=0','bin=1','bin=2'){
    if(!($log|Select-String -SimpleMatch $key)){throw "missing live path $key"}
}
$log | Select-String 'USED StepTargets|USED AntBatch|USED AntGather|GATHER tid=|PIPE tid='|ForEach-Object Line|Tee-Object validation.txt -Append
Copy-Item Mods/Plugins/EDF6CrowdPose.ini build/smoke.ini -Force
# Dedicated renderer regression. The tiny injection target is our own DLL
# copied under another filename for presence checks. Do not install it.
& "$Toolchain\g++.exe" @flags -Wno-unused-function -municode tests/render.cpp -o build/render.exe -ld3d11 -ld3dcompiler
if($LASTEXITCODE){throw 'compile render tests'}
New-Item -ItemType Directory -Force build/ref|Out-Null
if((Test-Path -LiteralPath build/ref/EfsBufferPool.dll) -or (Test-Path -LiteralPath build/EfsBufferPool.dll)){throw 'Unexpected test fixture already exists'}
$start=@(Get-Content -LiteralPath build/smoke.log -ErrorAction SilentlyContinue).Count
'0.9.9 production DLL, private EDF mapping and local Direct3D 11 WARP' | Set-Content render.txt -Encoding utf8
Copy-Item build/smoke.dll build/ref/EfsBufferPool.dll
try {
    foreach($mode in 'rollback','old','draw-off','cs-off','external','foreign-view','foreign-draw','foreign-cs','warp','four','legacy','unsupported','no-cache','adjacent','test','probe4','probe32','probe'){
        $cfg=if($mode -in 'test','probe','probe4','probe32'){'profiles/Test/EDF6CrowdPose.ini'}else{'Mods/Plugins/EDF6CrowdPose.ini'}
        Copy-Item $cfg build/smoke.ini -Force
        if($mode -eq 'test'){
            (Get-Content build/smoke.ini -Raw).Replace('FxCompare=0','FxCompare=1') | Set-Content build/smoke.ini -Encoding ascii
        }
        if($mode -eq 'adjacent'){Copy-Item build/smoke.dll build/EfsBufferPool.dll}
        if($mode -eq 'test' -and @(Get-Content build/smoke.log).Count -ne $start){throw 'Daily profile unexpectedly wrote a log'}
        if($mode -eq 'probe4'){
            $probeStart=@(Get-Content build/smoke.log).Count
            if(Get-Content build/smoke.log|Select-Object -Skip $start|Select-String 'ACTIVE ComputeProbe|^FXPROBE |^FXBYTES |^FXCPU '){throw 'ComputeProbe ran during FxCompare'}
        }
        try {
            & ./build/render.exe $GameDLL $mode | Tee-Object render.txt -Append
            if($LASTEXITCODE){throw "FX test $mode $LASTEXITCODE"}
        } finally {
            if($mode -eq 'adjacent'){Remove-Item -LiteralPath build/EfsBufferPool.dll}
        }
    }
} finally {
    Remove-Item -LiteralPath build/ref/EfsBufferPool.dll
    Copy-Item Mods/Plugins/EDF6CrowdPose.ini build/smoke.ini -Force
}
$fxlog=@(Get-Content build/smoke.log|Select-Object -Skip $start)
$probelog=@(Get-Content build/smoke.log|Select-Object -Skip $probeStart)
foreach($key in 'ACTIVE ComputeProbe','FXPROBE views=','FXBYTES views=','FXCPU views=','FXPOOL views=600 slots=32 promoted=4794','FXPOOL views=600 slots=16 promoted=4794','FXPOOL views=600 slots=4 promoted=0','FXPEAK views='){
    if(!($probelog|Select-String -SimpleMatch $key)){throw "missing compute probe trace $key"}
}
if($probelog|Select-String 'ACTIVE FxCompare|^FXTIME |^FXDISPATCH '){throw 'comparison arm in probe test'}
foreach($key in 'CrowdPose 0.9.9 installed','USED FxView immediate','USED EfsBufferPool path=quad','USED EfsBufferPool path=ring','USED EfsBufferPool path=distortion','USED ComputeInputPool','USED ComputeInputCache','FXCOUNT path=compute views=600','FXTIME path=quad','FXTIME path=compute','FXDISPATCH path=compute'){
    if(!($fxlog|Select-String -SimpleMatch $key)){throw "missing rendering trace $key"}
}
if($fxlog |Select-String 'OFF |REFUSED |ERROR '){throw 'render session declined'}
$fxlog | Tee-Object render.txt -Append
Get-FileHash $dll
