[CmdletBinding()]
param(
    [ValidateSet("build","materials","mesh","play","check","package","shipping","develop","cook","packdev","runpack")] [string] $Task="build",
    [string] $Scenario="tour",
    [string] $Engine="C:\Program Files\Epic Games\UE_5.8",
    [int] $Width=1600,[int] $Height=900,
    [ValidatePattern("^[a-zA-Z0-9][a-zA-Z0-9_.-]*$")] [string] $Variant="",
    [ValidatePattern("^[a-zA-Z0-9][a-zA-Z0-9_.-]*$")] [string] $Bucket="",
    [switch]$Launcher,
    [switch]$GraphsOnly,
    [string[]] $Extra=@()
)
$ErrorActionPreference="Stop"
$root = (Get-Item -LiteralPath "$PSScriptRoot\..").FullName
# MSVC can misread UTF-8 response files on machines using a legacy codepage.
$base=$root
if ($root -match '[^\x00-\x7F]') {
    $hash = [System.Security.Cryptography.SHA256]::Create().ComputeHash([Text.Encoding]::UTF8.GetBytes($root))
    $base=Join-Path ([IO.Path]::GetTempPath()) ("ApexGT-"+[BitConverter]::ToString($hash,0,6).Replace("-",""))
    if (!(Test-Path -LiteralPath $base)) { New-Item -ItemType Junction -Path $base -Target $root | Out-Null }
    $link=Get-Item -LiteralPath $base -Force
    if ($link.LinkType -ne "Junction" -or $link.Target -notcontains $root) { throw "Unexpected path at $base" }
}
$project="$base\ApexGT.uproject"
$batch="$Engine\Engine\Build\BatchFiles"
$editor="$Engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$common=@("-nosplash","-unattended","-NoP4","-NoSound","-NoCrashDialog","-NoLogTimes","-NoLiveCoding","-NoSteam","-stdout","-FullStdOutLogOutput")
if ($Task -in "build","shipping","develop") {
    $target=if ($Task -eq "build") { "ApexGTEditor" } else { "ApexGT" }
    $config=if ($Task -eq "shipping") { "Shipping" } else { "Development" }
    & "$batch\Build.bat" $target Win64 $config "-Project=$project" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5 @Extra
} elseif ($Task -eq "mesh") {
    & $editor $project -run=ApexBake -nullrhi "-Subset=$Scenario" @common @Extra
} elseif ($Task -eq "materials") {
    if ($Scenario -ne 'tour') {
        if ($Scenario -notmatch '^[A-Za-z0-9+]+$'){ throw 'Expected a list of material graphs' }
        if (!$GraphsOnly) { $Extra+=@("-ApexTextures") }
        $Extra+=@("-ApexGraphs=$Scenario")
    }
    & $editor $project -run=pythonscript "-script=$base\Tools\materials.py" -nullrhi @common @Extra
} elseif ($Task -in "package","packdev","cook") {
    $config=if ($Task -eq "packdev") { "Development" } else { "Shipping" }
    if (!$Variant) { $Variant=$config+"-"+(Get-Date -Format "yyyyMMdd-HHmmss") }
    if ($Task -ne "cook" -and (Test-Path -LiteralPath "$base\Release\$Variant")) { throw "Version already exists. Pick another version name." }
    $stage=Join-Path $base "Saved\StageVersions\$Variant"
    if (Test-Path -LiteralPath $stage) {
        $stage += "-" + [Guid]::NewGuid().ToString("N").Substring(0,12)
    }
    $argsUat=@("BuildCookRun","-project=$project","-noP4","-targetplatform=Win64","-clientconfig=$config","-unattended","-utf8output","-build","-cook","-map=/Engine/Maps/Entry","-nocompileeditor","-skipbuildeditor")
    if ($Task -ne "cook") { $argsUat+=@("-pak","-iostore","-compressed","-stage","-package","-archive","-nodebuginfo","-stagingdirectory=$stage","-archivedirectory=$base\Release\$Variant") }
    & "$batch\RunUAT.bat" @argsUat @Extra
} elseif ($Task -eq "play") {
    & "$Engine\Engine\Binaries\Win64\UnrealEditor.exe" $project -game -nosplash @Extra
} else {
    $captureDir=if($Bucket){Join-Path $base "Checks\$Bucket\Checks"}else{Join-Path $base 'Checks'}
    if(!(Test-Path -LiteralPath $captureDir)){[void](New-Item -ItemType Directory -Force -Path $captureDir)}
    $reportPath=Join-Path $captureDir 'run.txt'
    $previousReport=if(Test-Path -LiteralPath $reportPath){(Get-Item -LiteralPath $reportPath).LastWriteTimeUtc.Ticks}else{0}
    $checks=@("-RenderOffscreen","-windowed","-ResX=$Width","-ResY=$Height","-ForceRes","-NoVSync","-ApexTest=$Scenario","-ApexOutput=$captureDir")
    if ($Task -eq "runpack") {
        if (!$Variant) { $Variant="Shipping" }
        $exe=if ($Variant -notlike "Development*") {"ApexGT-Win64-Shipping.exe"} else {"ApexGT.exe"}
        $binary=if($Launcher){"$base\Release\$Variant\Windows\ApexGT.exe"}else{"$base\Release\$Variant\Windows\ApexGT\Binaries\Win64\$exe"}
        & $binary @common @checks @Extra | Out-Host
    } else {
        & $editor $project -game @common @checks @Extra
    }
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    if ($Task -eq "check" -and (Test-Path -LiteralPath "$base\Saved\Logs\ApexGT.log")) {
        $bad=Select-String -LiteralPath "$base\Saved\Logs\ApexGT.log" -Pattern 'Failed to compile Material /Game/|LogShaderCompilers: Error:|Failed to find shader map for /Game/' | Select-Object -First 3
        if ($bad) {throw ("Invalid game material in editor capture: "+($bad.Line -join ' '))}
    }
    if (!(Test-Path -LiteralPath $reportPath) -or (Get-Item -LiteralPath $reportPath).LastWriteTimeUtc.Ticks -le $previousReport) {
        throw "No fresh ApexGT test report"
    }
    $report=@(Get-Content -LiteralPath $reportPath -Encoding UTF8)
    if ($report -match '^FAIL\s| ERROR ') { throw "ApexGT test failure in Checks\run.txt" }
    $expected=if ($Scenario -eq "fleet") {111} elseif ($Scenario -eq "tour"){18} else {($Scenario -split '[+,]').Count}
    if (@($report -match '^[a-zA-Z0-9_]+ \d+x\d+ OK ').Count -ne $expected){throw "Incomplete ApexGT test report"}
}
exit $LASTEXITCODE
