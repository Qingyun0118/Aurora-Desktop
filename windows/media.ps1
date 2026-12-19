# Prepare the same images used by the GNOME version. Node + sharp only run at build time.
$ErrorActionPreference='Stop'
$build = Join-Path (Split-Path $PSScriptRoot -Parent) 'build'
$media = Join-Path $build 'media'
$source = Join-Path $build 'sources'
New-Item -ItemType Directory -Force -Path $source,"$media\wallpapers","$media\cursors","$media\icons" | Out-Null
function Get-AuroraAsset([string]$Url,[string]$File){
  if(Test-Path -LiteralPath $File){return}
  [Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
  Invoke-WebRequest -Uri $Url -OutFile "$File.part" -TimeoutSec 55 -UseBasicParsing
  Move-Item -LiteralPath "$File.part" -Destination $File
}
foreach($key in 'chihiro043','majo011','totoro041','howl049','totoro001','majo038','totoro029','howl011','chihiro011','chihiro041'){
  Get-AuroraAsset "https://www.ghibli.jp/gallery/$key.jpg" "$media\wallpapers\$key.jpg"
}
Get-AuroraAsset 'https://github.com/ful1e5/Bibata_Cursor/releases/download/v2.0.7/Bibata-Modern-Ice-Windows.zip' "$source\bibata.zip"
tar.exe -xf "$source\bibata.zip" -C "$media\cursors" --strip-components 1 'Bibata-Modern-Ice-Regular-Windows/*.cur' 'Bibata-Modern-Ice-Regular-Windows/*.ani'
if($LASTEXITCODE -ne 0){throw 'Cursor unpack failed'}
Get-AuroraAsset 'https://raw.githubusercontent.com/ful1e5/Bibata_Cursor/v2.0.7/LICENSE' "$media\cursors\LICENSE.txt"
$white='https://raw.githubusercontent.com/vinceliuice/WhiteSur-icon-theme/73d8040da51a9ed74e47c7366e7e9ff437601a5c'
Get-AuroraAsset "$white/COPYING" "$media\icons\COPYING"
if(Test-Path -LiteralPath "$media\icons\ubuntu.png"){ Remove-Item -LiteralPath "$media\icons\ubuntu.png" -Force }
$sharpNodeModules = $null
foreach($cand in @((npm root -g 2>$null)) + @(Get-ChildItem "$env:LOCALAPPDATA\npm-cache\_npx" -Directory -ErrorAction SilentlyContinue | ForEach-Object { Join-Path $_.FullName 'node_modules' })){
  if($cand -and (Test-Path -LiteralPath (Join-Path $cand 'sharp'))){ $sharpNodeModules = $cand; break }
}
function Convert-AuroraSvg([string]$Svg,[string]$Png){
  if($sharpNodeModules){ $env:NODE_PATH = $sharpNodeModules }
  node -e "require('sharp')(process.argv[1],{density:144}).resize(112,112).png().toFile(process.argv[2])" $Svg $Png
  if($LASTEXITCODE -ne 0){throw "Conversion failed: $Svg"}
}
$altApps=@('file-manager','preferences-system','terminal','accessories-text-editor','visual-studio-code','calc','eog','preferences-system-time','gnome-music','accessories-camera','accessories-screenshot','file-roller','internet-mail','softwarecenter','utilities-system-monitor')
$stdApps=@('view-app-grid','microsoft-edge','google-chrome','firefox','wechat','telegram','codex-desktop','zotero','antigravity','openai')
foreach($name in $altApps){
  Get-AuroraAsset "$white/alternative/apps/scalable/$name.svg" "$source\alt-$name.svg"
  Convert-AuroraSvg "$source\alt-$name.svg" "$media\icons\$name.png"
}
foreach($place in 'user-trash','user-trash-full'){
  Get-AuroraAsset "$white/alternative/places/scalable/$place.svg" "$source\alt-$place.svg"
  Convert-AuroraSvg "$source\alt-$place.svg" "$media\icons\$place.png"
}
foreach($name in $stdApps){
  Get-AuroraAsset "$white/src/apps/scalable/$name.svg" "$source\$name.svg"
  Convert-AuroraSvg "$source\$name.svg" "$media\icons\$name.png"
}
