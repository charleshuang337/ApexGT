[CmdletBinding()]
param([string]$Version,[string]$Destination=(Join-Path $PSScriptRoot 'Recovered'))
$ErrorActionPreference='Stop'
$versions=(Get-Content -LiteralPath (Join-Path $PSScriptRoot 'ApexGT-Archive-Index.json') -Encoding UTF8 -Raw | ConvertFrom-Json)
if(!$Version) {
    for($i=0;$i -lt $versions.Count;$i++){
        Write-Output ("{0,2}. {1}   {2}" -f ($i+1),$versions[$i].version,$versions[$i].title)
    }
    $selection=[int](Read-Host 'Version number')
    if($selection -lt 1 -or $selection -gt $versions.Count){throw 'Invalid selection'}
    $Version=$versions[$selection-1].version
}
if($Version -notmatch '^v\d+\.\d+\.\d+(?:-G920)?$'){throw 'Invalid version'}
$row=@($versions|Where-Object {$_.version -ceq $Version})
if($row.Count -ne 1){throw 'Version not in catalogue'}
$one=$row[0]
$stem="ApexGT-$Version-Win64"
$url="https://github.com/charleshuang337/ApexGT/releases/download/$($one.tag)/$stem.zip"
if($one.url -cne $url -or $one.tag -notin @($Version,'archive-win64-01','archive-win64-02') -or $one.sha256 -notmatch '^[a-f0-9]{64}$'){throw 'Invalid record'}
[void](New-Item -ItemType Directory -Force -Path $Destination)
$dest=(Get-Item -LiteralPath $Destination).FullName
$zip=Join-Path $dest ($stem+'.zip')
$dir=Join-Path $dest $stem
if(Test-Path -LiteralPath $dir){throw 'A recovery already exists. Choose an empty destination to avoid overwriting it.'}
if(!(Test-Path -LiteralPath $zip)){
    $partial=Join-Path $dest ($stem+'.zip.partial')
    & curl.exe --fail --location --proto '=https' --proto-redir '=https' --retry 3 --continue-at - --output $partial $url
    if($LASTEXITCODE -ne 0){throw 'Download interrupted. Run again to resume.'}
    if((Get-Item -LiteralPath $partial).Length -ne $one.bytes -or (Get-FileHash -LiteralPath $partial).Hash -ne $one.sha256){throw 'Archive digest mismatch'}
    [System.IO.File]::Move($partial,$zip)
}
if((Get-FileHash -LiteralPath $zip).Hash -ne $one.sha256){throw 'Archive digest mismatch'}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$read=[System.IO.Compression.ZipFile]::OpenRead($zip)
try{
    if($read.Entries.Count -ne $one.files){throw 'Unexpected file count'}
    foreach($entry in $read.Entries){
        if(!$entry.FullName.StartsWith($stem+'/') -or $entry.FullName.Contains('..') -or $entry.FullName.Contains('\') -or $entry.FullName.Contains(':')){throw 'Invalid archive entry'}
    }
}finally{$read.Dispose()}
[System.IO.Compression.ZipFile]::ExtractToDirectory($zip,$dest)
$exe=Join-Path $dir 'ApexGT\Binaries\Win64\ApexGT-Win64-Shipping.exe'
if((Get-FileHash -LiteralPath $exe).Hash -ne $one.exe){throw 'Game file digest mismatch'}
Write-Output ('Game restored. Open '+(Join-Path $dir 'ApexGT.exe'))
