[CmdletBinding()]
param(
  [string]$Version,
  [string]$Destination=(Join-Path $PSScriptRoot 'Recovered'),
  [string]$Source,
  [switch]$CheckOnly
)
# Optional local archive sources. Default downloads only. Never launch or
# replace the game, remove other files, or access any driver profile.
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$indexPath=Join-Path $PSScriptRoot 'ApexGT-Archive-Index.json'
if((Get-FileHash -LiteralPath $indexPath -Algorithm SHA256).Hash -ne '201c62f45a85375e82715e5582fc7008cae1db348e36a5e353eadee75ed73294'){throw 'Restore index has changed. Use the matching script and index.'}
$versions=Get-Content -LiteralPath $indexPath -Encoding UTF8 -Raw|ConvertFrom-Json
if($versions.Count -ne 22){throw 'Expected 22 editions'}
if(!$Version){
   for($i=0;$i -lt $versions.Count;$i++){
     Write-Output ("{0,2}. {1}    {2}" -f ($i+1),$versions[$i].version,$versions[$i].title)
   }
   $selection=[int](Read-Host 'Version number')
   if($selection -lt 1 -or $selection -gt $versions.Count){throw 'Invalid selection'}
   $Version=$versions[$selection-1].version
}
if($Version -notmatch '^v?([123]\.\d+)(?:\.0)?$'){throw 'Select a listed x.y version'}
$Version='v'+$Matches[1]+'.0'
$rows=@($versions|Where-Object {$_.version -ceq $Version})
if($rows.Count -ne 1){throw 'Unknown version'}
$one=$rows[0]
$stem="ApexGT-$Version-Win64"
$tag=$one.tag
if($tag -cnotin @($Version,'archive-win64-01','archive-win64-02','archive-win64-03','archive-win64-06')){throw 'Unsupported release tag'}
$prefix="https://github.com/charleshuang337/ApexGT/releases/download/$tag/"
$names=switch($one.mode){
   'together'{@("$stem-1of2.zip","$stem-2of2.zip")}
   'join'{@("$stem.zip.001","$stem.zip.002")}
   'single'{@("$stem.zip")}
   default{throw 'Invalid archive mode'}
}
if(($names -join '|') -cne (($one.downloads|ForEach-Object{$_.name}) -join '|')){throw 'Invalid package selection'}
function Get-ApexDirectory([string]$Folder,[bool]$Create){
   $Folder=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Folder)
   if($Create -and !(Test-Path -LiteralPath $Folder)){
       [void][IO.Directory]::CreateDirectory([IO.Path]::GetFullPath($Folder))
   }
   $d=Get-Item -LiteralPath $Folder -Force
   if(!$d.PSIsContainer -or $d.PSProvider.Name -ne 'FileSystem' -or ($d.Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Choose a normal local directory'}
   return $d.FullName
}
function Test-ApexArchive([string]$Path,[long]$Size,[string]$Hash){
   $f=Get-Item -LiteralPath $Path -Force
   if($f.PSIsContainer -or ($f.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $f.Length -ne $Size){throw "Wrong file or length in $Path"}
   if($Hash -notmatch '^[a-f0-9]{64}$' -or (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Hash){throw "SHA-256 mismatch in $Path"}
}
$dest=Get-ApexDirectory $Destination $true
$cache=if($Source){Get-ApexDirectory $Source $false}else{$dest}
$out=Join-Path $dest $stem
if(!$CheckOnly -and (Test-Path -LiteralPath $out)){throw "Game folder already exists. Use an empty destination. $out"}
$paths=@()
$total=[long]0
foreach($part in $one.downloads){
  $path=Join-Path $cache $part.name
  $length=[long]$part.size
  $total+=$length
  if($length -lt 1000 -or $length -ge 2147483648){throw 'Unexpected archive length'}
  if((Test-Path -LiteralPath $path) -and ((Get-Item -LiteralPath $path -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Cannot write through a link'}
  if(!$Source -and (!(Test-Path -LiteralPath $path) -or (Get-Item -LiteralPath $path).Length -lt $length)){
     $url=$prefix+$part.name
     if($url -cne $part.url){throw 'Invalid source'}
     Write-Output ("Downloading "+$part.name)
     & curl.exe --fail --location --proto '=https' --proto-redir '=https' --retry 3 --continue-at - --output $path -- $url
     if($LASTEXITCODE){throw 'Download interrupted. Run again to resume.'}
  }
  Test-ApexArchive $path $length $part.sha256
  Write-Output ("Verified "+$part.name)
  $paths+=$path
}
if($one.mode -eq 'join'){
  $combined=Join-Path $dest ($stem+'.zip')
  if(!(Test-Path -LiteralPath $combined)){
    $outputFile=[IO.File]::Open($combined,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try{
       foreach($p in $paths){
          $inputFile=[IO.File]::OpenRead($p)
          try{$inputFile.CopyTo($outputFile,4194304)}finally{$inputFile.Dispose()}
       }
    }finally{$outputFile.Dispose()}
  }
  Test-ApexArchive $combined $total $one.combinedSha256
  $paths=@($combined)
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$known=@{}
$bytes=[long]0
$rootPath=[IO.Path]::GetFullPath($out)+'\'
foreach($p in $paths){
  $z=[System.IO.Compression.ZipFile]::OpenRead($p)
  try{
    foreach($entry in $z.Entries){
       $k=$entry.FullName
       if(!$k.StartsWith($stem+'/',[StringComparison]::Ordinal) -or $k.Contains('..') -or $k.Contains('\') -or $k.Contains(':') -or !$entry.Name -or $known.ContainsKey($k)){throw 'Unexpected member or duplicate'}
       $sub=[IO.Path]::GetFullPath((Join-Path $dest $k))
       if(!$sub.StartsWith($rootPath,[StringComparison]::OrdinalIgnoreCase)){throw 'Unsafe archive path'}
       $bytes+=$entry.Length
       $known[$k]=$true
    }
  }finally{$z.Dispose()}
}
if($known.Count -ne $one.files -or $bytes -ne $one.gameBytes -or !$known.ContainsKey($stem+'/ApexGT.exe')){throw 'Incomplete package'}
if($CheckOnly){Write-Output ("Verified "+$Version+"  "+$known.Count+" files");return}
if(Test-Path -LiteralPath $out){throw 'Restore location occupied'}
foreach($p in $paths){[System.IO.Compression.ZipFile]::ExtractToDirectory($p,$dest)}
$game=Join-Path $out 'ApexGT\Binaries\Win64\ApexGT-Win64-Shipping.exe'
$boot=Join-Path $out 'ApexGT.exe'
if((Get-FileHash -LiteralPath $game -Algorithm SHA256).Hash -ne $one.exe -or (Get-FileHash -LiteralPath $boot -Algorithm SHA256).Hash -ne $one.launcher){throw 'Program digest mismatch'}
Write-Output ("Restored "+$Version+"  "+$known.Count+" files.  Open "+$boot)