param(
  [Parameter(Mandatory = $true)][string]$Port,
  [Parameter(Mandatory = $true)][string]$Bin
)
$ErrorActionPreference = "Stop"
$bytes = [IO.File]::ReadAllBytes((Resolve-Path $Bin))
if ($bytes.Length -lt 100000 -or $bytes[0] -ne 0xE9) {
  throw "That file is not a firmware .bin"
}
$sp = New-Object System.IO.Ports.SerialPort $Port, 115200, None, 8, One
$sp.ReadTimeout = 20000
$sp.WriteTimeout = 20000
$sp.Open()
try {
  $sp.DiscardInBuffer()
  $sp.Write("CTWXUPD $($bytes.Length)`n")
  $deadline = (Get-Date).AddSeconds(20)
  $reply = ""
  while ((Get-Date) -lt $deadline -and $reply -notmatch "CTWX READY") {
    if ($sp.BytesToRead -gt 0) { $reply += $sp.ReadExisting() }
    else { Start-Sleep -Milliseconds 50 }
    if ($reply -match "CTWX BAD") { throw "The board refused the update." }
  }
  if ($reply -notmatch "CTWX READY") { throw "The board did not answer. Open Settings > UPDATE and tap USB UPDATE first." }
  $off = 0
  while ($off -lt $bytes.Length) {
    $n = [Math]::Min(1024, $bytes.Length - $off)
    $sp.Write($bytes, $off, $n)
    $off += $n
    $ack = $sp.ReadByte()
    if ($ack -ne [int][char]'K') { throw "The board stopped taking firmware." }
    Write-Progress -Activity "Sending firmware" -PercentComplete ([int](100 * $off / $bytes.Length))
  }
  $deadline = (Get-Date).AddSeconds(30)
  $reply = ""
  while ((Get-Date) -lt $deadline -and $reply -notmatch "CTWX OK") {
    if ($sp.BytesToRead -gt 0) { $reply += $sp.ReadExisting() }
    else { Start-Sleep -Milliseconds 50 }
    if ($reply -match "CTWX BAD") { throw "The board rejected the firmware." }
  }
  if ($reply -notmatch "CTWX OK") { throw "The board did not confirm the update." }
  Write-Host "Update sent. The board is restarting."
} finally {
  $sp.Close()
}
