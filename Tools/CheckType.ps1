# Developer check only. No font downloads or system-wide font registration.
$ErrorActionPreference='Stop'
$base=Split-Path -Parent $PSScriptRoot
Add-Type -AssemblyName PresentationCore
$needed=[Collections.Generic.HashSet[char]]::new()
foreach($c in 32..126){[void]$needed.Add([char]$c)}
$files=@(Get-ChildItem -LiteralPath "$base\Source\SurvivalLab" -File | Where-Object {$_.Extension -in '.h','.cpp'})
$files+=Get-ChildItem -LiteralPath "$base\Content\ClinicTables" -File -Filter '*.csv'
$files+=Get-ChildItem -LiteralPath "$base\Tools\District" -File -Filter '*.py'
foreach($file in $files){
    $nonAscii=[regex]::Replace([IO.File]::ReadAllText($file.FullName),'[\x00-\x7f]','')
    $needed.UnionWith($nonAscii.ToCharArray())
}
foreach($weight in 'Medium','Heavy'){
    $name="Dispatch$weight.ttf"
    $face=[Windows.Media.GlyphTypeface]::new([Uri](Join-Path $base "Content\FogFonts\$name"))
    $map=$face.CharacterToGlyphMap
    $missing=@(foreach($c in $needed){if(!$map.ContainsKey([int]$c) -or !$map[[int]$c]){'U+{0:X4} ({1})' -f [int]$c,$c}})
    if($missing){throw "$name missing $($missing -join ', '). Rebuild with Tools/dispatch_type.py --source <NotoSansSC-VF.ttf>"}
}
# The live ammo, vitals and currency fields use their own two dial faces.
$numeric='0123456789:,.+-/% °CRkgBPM×−'
foreach($name in 'BarlowCondensed-Bold.ttf','Rajdhani-SemiBold.ttf'){
    $face=[Windows.Media.GlyphTypeface]::new([Uri](Join-Path $base "Content\FogFonts\$name"))
    $map=$face.CharacterToGlyphMap
    $missing=@(foreach($c in $numeric.ToCharArray()){if(!$map.ContainsKey([int]$c) -or !$map[[int]$c]){'U+{0:X4} ({1})' -f [int]$c,$c}})
    if($missing){throw "$name missing $($missing -join ', ')"}
}
"RIDGE_TEXT_OK $($needed.Count) characters x 2 weights, $($numeric.Length) display characters x 2 numeric faces"
