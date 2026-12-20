param([switch]$RefreshMedia, [switch]$Offline, [switch]$PackageOnly)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$build=Join-Path $root 'build'
$bin=Join-Path $build 'win'
$out=Join-Path $build 'release'
$package=Join-Path $out 'Aurora-Desktop-Windows-x64-v1.2.2.1'
if($RefreshMedia -or -not (Test-Path -LiteralPath "$build\media\icons\calc.png")){
    if($Offline){ throw 'Missing offline assets. Run windows/media.ps1 first.' }
    & "$PSScriptRoot\media.ps1"
}
foreach($item in 'wallpapers\chihiro043.jpg','wallpapers\majo011.jpg','icons\file-manager.png','icons\user-trash-full.png','cursors\Pointer.cur','icons\COPYING','cursors\LICENSE.txt'){
    if(-not (Test-Path -LiteralPath "$build\media\$item")){throw "Missing asset: $item"}
}
cmake -S $PSScriptRoot -B $bin -G 'MinGW Makefiles' -DCMAKE_BUILD_TYPE=Release
if($LASTEXITCODE){throw 'CMake configuration failed'}
cmake --build $bin --parallel 3
if($LASTEXITCODE){throw 'Build failed'}
if(-not $PackageOnly){
    ctest --test-dir $bin --output-on-failure
    if($LASTEXITCODE){throw 'CTest failed'}
}
if((Get-Item -LiteralPath "$bin\Aurora.exe").VersionInfo.FileVersion -ne '1.2.2.1'){
    throw 'Expected a freshly built Aurora v1.2.2.1 executable'
}
cmake --install $bin --prefix $package
if($LASTEXITCODE){throw 'Installation failed'}
# Only distribute the intended files, even if this install has been tested locally.
$files=foreach($file in 'Aurora.exe','AuroraHelper.exe','media','Restore.cmd','README.md','LICENSE'){
    Join-Path $package $file
}
Compress-Archive -LiteralPath $files -DestinationPath "$package.zip" -CompressionLevel Optimal -Force
Get-FileHash -LiteralPath "$package.zip" -Algorithm SHA256
