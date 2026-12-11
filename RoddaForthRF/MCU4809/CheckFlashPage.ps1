$hex = "$PSScriptRoot\Debug\MCU4809.hex"


$start = 0x7100
$end   = 0x9FFF

$base = 0
$occupied = 0

foreach ($line in Get-Content $hex) {

    if (-not $line.StartsWith(":")) { continue }

    $count = [Convert]::ToInt32($line.Substring(1,2),16)
    $addr  = [Convert]::ToInt32($line.Substring(3,4),16)
    $type  = [Convert]::ToInt32($line.Substring(7,2),16)

    switch ($type) {
        0 {
            for ($i = 0; $i -lt $count; $i++) {
                $absolute = $base + $addr + $i

                if ($absolute -ge $start -and $absolute -le $end) {
                    $occupied++
                    Write-Host ("Occupied: 0x{0:X4}" -f $absolute)
                }
            }
        }
        2 {
            $base = [Convert]::ToInt32($line.Substring(9,4),16) * 16
        }
        4 {
            $base = [Convert]::ToInt32($line.Substring(9,4),16) * 65536
        }
    }
}

if ($occupied -eq 0) {
    Write-Host "PASS: Flash page 0x7100-0x9FFF is unused in HEX." -ForegroundColor Green
}
else {
    Write-Host "FAIL: $occupied occupied bytes." -ForegroundColor Red
}