$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Speech
$phrases = Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $PSScriptRoot '../Simulation/calls-zh.json') | ConvertFrom-Json
$voice = New-Object System.Speech.Synthesis.SpeechSynthesizer
$voice.SelectVoice('Microsoft Huihui Desktop')
$voice.Rate = 2
$format = [System.Speech.AudioFormat.SpeechAudioFormatInfo]::new(16000, [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Mono)
$pack = [System.IO.MemoryStream]::new()
$offsets = [ordered]@{}
foreach ($part in $phrases.PSObject.Properties) {
  $stream = [System.IO.MemoryStream]::new()
  $voice.SetOutputToAudioStream($stream,$format)
  $voice.Speak([string]$part.Value)
  $voice.SetOutputToNull()
  $samples=$stream.ToArray()
  $first=0
  $end=$samples.Length
  while($first -lt $end-2 -and [Math]::Abs([int][BitConverter]::ToInt16($samples,$first)) -lt 80){$first+=2}
  while($end -gt $first+2 -and [Math]::Abs([int][BitConverter]::ToInt16($samples,$end-2)) -lt 80){$end-=2}
  $first=[Math]::Max(0,$first-600)
  $end=[Math]::Min($samples.Length,$end+1200)
  $offsets[$part.Name]=@(($pack.Length/2),(($end-$first)/2))
  $pack.Write($samples,$first,($end-$first))
  $stream.Dispose()
}
$assets = (Resolve-Path (Join-Path $PSScriptRoot '../Simulation')).Path
[System.IO.File]::WriteAllBytes((Join-Path $assets 'extra-voice.pcm'),$pack.ToArray())
[System.IO.File]::WriteAllText((Join-Path $assets 'extra-voice.json'),($offsets | ConvertTo-Json -Compress))
$voice.Dispose()
Write-Output "Radio calls: $($offsets.Count), PCM bytes: $($pack.Length)"
$pack.Dispose()
