# Read final, tonemapped UE frames. A visible MID parameter alone is insufficient.
param([Parameter(Mandatory)][string]$Directory,[datetime]$Since=[datetime]::MinValue)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
foreach($lens in 1,2){
    foreach($surface in 0,1,2){
        $file=Get-Item -LiteralPath (Join-Path $Directory "visor-contrast-$lens-$surface.png")
        if($file.LastWriteTimeUtc.AddSeconds(1) -lt $Since){throw "Stale sight capture: $file"}
        $bitmap=[System.Drawing.Bitmap]::new($file.FullName)
        try{
            $cx=[int]($bitmap.Width/2);$cy=[int]($bitmap.Height/2)
            $scale=$bitmap.Width/1280.0
            $signal=0
            for($x=$cx-6;$x -le $cx+6;++$x){
                for($y=$cy-6;$y -le $cy+6;++$y){
                    $p=$bitmap.GetPixel($x,$y)
                    if(($p.R-[Math]::Max($p.G,$p.B)) -ge 65){++$signal}
                }
            }
            if($signal -lt 4){throw "Centre mark lost on $file"}
            if($surface -eq 2){continue}
            # Sample the horizontal scale outside the central chevron and ring.
            # Mask and lens vignette can darken the rim. Sample the actual target
            # near the centre, between the reticle and the housing.
            $samples=foreach($dx in -24,-18,-12,12,18,24){
                foreach($dy in -25,-21,-17,17,21,25){
                    [int]$bitmap.GetPixel($cx+[int]($dx*$scale),$cy+[int]($dy*$scale)).G
                }
            }
            $background=($samples | Sort-Object)[[int]($samples.Count/2)]
            $difference=0.;$count=0
            for($dx=[int](44*$scale);$dx -le [int](92*$scale);++$dx){
                foreach($x in ($cx-$dx),($cx+$dx)){
                    $nearby=[int]$bitmap.GetPixel($x,$cy-[int](8*$scale)).G
                    $contrast=0
                    for($y=$cy-3;$y -le $cy+3;++$y){
                        $contrast=[Math]::Max($contrast,[Math]::Abs([int]$bitmap.GetPixel($x,$y).G-$nearby))
                    }
                    $difference+=$contrast;++$count
                }
            }
            $difference/=$count
            Write-Output ('SIGHT_READ lens={0} wall={1} centre={2} background={3:F1} scale={4:F1}' -f $lens,$surface,$signal,$background,$difference)
            if(($surface -eq 0 -and $background -lt 200) -or ($surface -eq 1 -and $background -gt 32)){throw "Target luminance out of range: $file"}
            if($lens -eq 2 -and $difference -lt 18){throw "Scope markings lost on $file"}
        }finally{$bitmap.Dispose()}
    }
}
