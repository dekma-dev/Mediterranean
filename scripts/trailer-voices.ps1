# Render a directory of isolated Russian dialogue takes using installed voices.
param([string]$OutputDirectory="build-trailer-bells")
$ErrorActionPreference="Stop"
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$voices=[Windows.Media.SpeechSynthesis.SpeechSynthesizer,Windows.Media.SpeechSynthesis,ContentType=WindowsRuntime]::AllVoices
$streamType=[Windows.Media.SpeechSynthesis.SpeechSynthesisStream,Windows.Media.SpeechSynthesis,ContentType=WindowsRuntime]
$waitMethod=[System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
    $_.Name -eq 'AsTask' -and $_.IsGenericMethod -and $_.GetGenericArguments().Count -eq 1 -and
    $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'
} | Select-Object -First 1
$waitSpeech=$waitMethod.MakeGenericMethod($streamType)
$path=[IO.Directory]::CreateDirectory((Join-Path $OutputDirectory "dialogue"))
$lines=Get-Content -Encoding UTF8 -Raw (Join-Path $PSScriptRoot "trailer-lines.json") | ConvertFrom-Json
$index=0
foreach ($line in $lines) {
    $performer=$line[1]
    $installed=$voices | Where-Object { $_.DisplayName -eq "Microsoft $performer" -and $_.Language -eq "ru-RU" } | Select-Object -First 1
    if (!$installed) {throw "Missing local Russian voice $performer"}
    $voice=New-Object Windows.Media.SpeechSynthesis.SpeechSynthesizer
    $voice.Voice=$installed
    $text=[Security.SecurityElement]::Escape($line[4])
    $xml='<speak version="1.0" xmlns="http://www.w3.org/2001/10/synthesis" xml:lang="ru-RU"><prosody rate="{0}%" pitch="{1}%">{2}</prosody></speak>' -f $line[2],$line[3],$text
    $task=$waitSpeech.Invoke($null,@($voice.SynthesizeSsmlToStreamAsync($xml)))
    $take=$task.GetAwaiter().GetResult()
    $source=[IO.WindowsRuntimeStreamExtensions]::AsStreamForRead($take)
    $dest=[IO.File]::Create((Join-Path $path.FullName ("line-{0:00}.wav" -f $index)))
    try { $source.CopyTo($dest); Write-Output "$index $performer $($dest.Length)" }
    finally { $dest.Dispose(); $source.Dispose(); $voice.Dispose() }
    $index++
}
