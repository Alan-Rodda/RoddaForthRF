$port = "COM6"

Write-Host "Touching $port at 1200 baud..."

$serial = New-Object System.IO.Ports.SerialPort
$serial.PortName = $port
$serial.BaudRate = 1200
$serial.DtrEnable = $true
$serial.Open()

Start-Sleep -Milliseconds 100

$serial.DtrEnable = $false
$serial.Close()

Write-Host "Waiting for programmer..."
Start-Sleep -Seconds 1

$avrdude = "$env:LOCALAPPDATA\Arduino15\packages\arduino\tools\avrdude\6.3.0-arduino17\bin\avrdude.exe"
$config = "$env:LOCALAPPDATA\Arduino15\packages\arduino\tools\avrdude\6.3.0-arduino17\etc\avrdude.conf"

& $avrdude `
    "-C$config" `
    -v `
    -p atmega4809 `
    -c jtag2updi `
    -P $port `
    -b 115200 `
    "-Ufuse0:r:-:h" `
    "-Ufuse1:r:-:h" `
    "-Ufuse2:r:-:h" `
    "-Ufuse5:r:-:h" `
    "-Ufuse6:r:-:h" `
    "-Ufuse7:r:-:h" `
    "-Ufuse8:r:-:h"