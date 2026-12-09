$port = "COM6"

Write-Host "Touching $port at 1200 baud..."

# Use Waveshare device programmer with Microchip Studio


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
$hex = "$PSScriptRoot\Debug\MCU328P.hex"


& $avrdude `
    "-C$config" `
    -v `
    -p atmega4809 `
    -c jtag2updi `
    -P $port `
    -b 115200 `
    -e `
    -D `
    "-Uflash:w:${hex}:i"