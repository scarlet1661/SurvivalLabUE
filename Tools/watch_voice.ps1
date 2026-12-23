# Windows PowerShell 5.1. Offline scratch dialogue for the private listening test.
# WinRT renders to a memory stream. No speakers, registry changes or network.
param([Parameter(Mandatory=$true)][string]$Destination,[switch]$Bulletin)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$tts=[Windows.Media.SpeechSynthesis.SpeechSynthesizer,Windows.Media.SpeechSynthesis,ContentType=WindowsRuntime]
$streamType=[Windows.Media.SpeechSynthesis.SpeechSynthesisStream,Windows.Media.SpeechSynthesis,ContentType=WindowsRuntime]
$job=([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
    $_.Name -eq 'AsTask' -and $_.IsGenericMethod -and $_.GetParameters().Count -eq 1 -and
    $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation' + [char]96 + '1'
} | Select-Object -First 1).MakeGenericMethod($streamType)
$root=Split-Path -Parent $PSScriptRoot
$source=Get-Content -LiteralPath "$root/Source/SurvivalLab/FogWatch.h" -Encoding UTF8 -Raw
$lines=[regex]::Matches($source,'TEXT\("([^"]+)"\)\s*,\s*\{[-\d]+,[-\d]+,0\},-?90\}')
$reply=[regex]::Matches(($source -split 'Playback\[\]=\{')[1].Split('}')[0],'TEXT\("([^"]+)"\)')
$stops=[regex]::Matches($source,'TEXT\("([^"]+)"\),TEXT\("([NE]\d)"\)')
if($lines.Count -ne 2 -or $reply.Count -ne 3 -or $stops.Count -ne 6){throw 'Check the text and station ids in FogWatch.h'}
New-Item -ItemType Directory -Force -Path $Destination|Out-Null
function Write-WatchLine([string]$Id,[string]$Actor,[string]$Words){
    $v=$tts::new()
    $voice=$tts::AllVoices|Where-Object {$_.DisplayName -eq "Microsoft $Actor" -and $_.Language -eq 'zh-CN'}|Select-Object -First 1
    if(!$voice){throw "Chinese voice unavailable: $Actor"}
    $v.Voice=$voice
    try{
        $operation=$v.SynthesizeTextToStreamAsync($Words)
        $task=$job.Invoke($null,@($operation))
        $rendered=$task.GetAwaiter().GetResult()
        $bytes=[IO.WindowsRuntimeStreamExtensions]::AsStreamForRead($rendered)
        try{
            $dst=[IO.File]::Create((Join-Path $Destination ($Id+'.wav')))
            try{$bytes.CopyTo($dst);if($dst.Length -lt 4096){throw "No samples: $Id"};"$Id  $Actor  $($dst.Length)"}
            finally{$dst.Dispose()}
        }finally{$bytes.Dispose();$rendered.Dispose()}
    }finally{$v.Dispose()}
}
if($Bulletin){
    $scriptText=Get-Content -LiteralPath "$root/Source/SurvivalLab/FogBulletin.h" -Encoding UTF8 -Raw
    $news=[regex]::Matches($scriptText,'TEXT\("(\w+)"\),TEXT\("([^"]+)"\)')
    if($news.Count -ne 8){throw 'Check FogBulletin.h'}
    for($i=0;$i -lt $news.Count;$i++){
        Write-WatchLine "line$i" $news[$i].Groups[1].Value $news[$i].Groups[2].Value
    }
    return
}
Write-WatchLine 'call' 'Kangkang' $lines[0].Groups[1].Value
Write-WatchLine 'answer' 'Yaoyao' $lines[1].Groups[1].Value
$actors=@('Kangkang','Yaoyao','Kangkang')
for($i=0;$i -lt 3;$i++){Write-WatchLine "reply$i" $actors[$i] $reply[$i].Groups[1].Value}
$title=[regex]::Match($source,'FString\(TEXT\("([^"]+)\s+/\s+"\)\)').Groups[1].Value.Trim()
if(!$title){throw 'No forecast lead-in'}
foreach($s in $stops){Write-WatchLine $s.Groups[2].Value 'Huihui' ($title+[char]0xFF0C+$s.Groups[1].Value)}
