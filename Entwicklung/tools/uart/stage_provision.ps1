[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$Provision,[Parameter(Mandatory=$true)][string]$Port,[int]$Baud=460800)
$ErrorActionPreference='Stop'
foreach($n in @('settings','web-auth','slot-identities')){if(!(Test-Path -LiteralPath (Join-Path $Provision $n) -PathType Leaf)){throw "Missing $n"}}
$serial=[IO.Ports.SerialPort]::new($Port,$Baud,'None',8,'One')
$serial.Handshake='None';$serial.ReadTimeout=1000;$serial.WriteTimeout=15000;$serial.Encoding=[Text.Encoding]::ASCII
$script:id=0
$script:buf=''
function Wait-Token([string]$Token,[int]$Seconds=20){
 $watch=[Diagnostics.Stopwatch]::StartNew()
 while($watch.Elapsed.TotalSeconds -lt $Seconds){
  $script:buf+=$serial.ReadExisting()
  if($script:buf.Contains('JW_REJECTED') -or $script:buf.Contains('__JWR_ERR_')){throw 'Kamera hat die Binaerdatei verworfen.'}
  $i=$script:buf.IndexOf($Token,[StringComparison]::Ordinal)
  if($Token -eq 'JW_READY_BINARY' -and $script:buf.Contains('JW_ALREADY_VERIFIED')){return 'JW_ALREADY_VERIFIED'}
  if($i -ge 0){$out=$script:buf.Substring(0,$i+$Token.Length);$script:buf=$script:buf.Substring($i+$Token.Length);return $out}
  if($script:buf.Length -gt 100000){throw 'Zu viel unerwartete Konsolenausgabe.'}
  Start-Sleep -Milliseconds 5
 }
 throw "Keine erwartete Rueckmeldung: $Token"
}
function Send-Line([string]$Line){
 $line=$Line+"`r"
 for($i=0;$i -lt $line.Length;$i+=32){$serial.Write($line.Substring($i,[Math]::Min(32,$line.Length-$i)));Start-Sleep -Milliseconds 4}
}
function Command([string]$Line,[int]$Seconds=30){
 $script:id++;$tag='{0:D6}' -f $script:id
 Send-Line "( $Line ) && { echo -n __JWR_; echo ACK_$tag; } || { echo -n __JWR_; echo ERR_$tag; }"
 $r=Wait-Token "__JWR_ACK_$tag" $Seconds
 return $r
}
function Send-Helper([string]$Name,[string]$Target,[string]$Expected){
 $p=$Name
 if((Get-FileHash -LiteralPath $p -Algorithm MD5).Hash.ToLowerInvariant() -ne $Expected){throw 'Helper-Pruefsumme ungueltig.'}
 $r=Command "if [ -f $Target ]; then md5sum $Target; fi"
 if($r -match ("(?m)^"+[regex]::Escape($Expected)+"[ \t]+")){Write-Host "Helper bereits verifiziert: $Target";return}

 $bytes=[IO.File]::ReadAllBytes($p)
 [void](Command "umask 077; : > $Target.part")
 for($off=0;$off -lt $bytes.Length;$off+=96){
  $n=[Math]::Min(96,$bytes.Length-$off);$s=[Text.StringBuilder]::new(4*$n)
  for($j=0;$j -lt $n;$j++){[void]$s.AppendFormat('\x{0:x2}',[int]$bytes[$off+$j])}
  [void](Command ("echo -ne '"+$s.ToString()+"' >> $Target.part"))
  if(($off % 4800) -eq 0){Write-Progress -Activity "UART: $Name" -PercentComplete (100*$off/$bytes.Length)}
 }
 [void](Command "md5sum $Target.part | grep -q '^$Expected ' && mv $Target.part $Target && chmod 700 $Target")
 Write-Progress -Activity "UART: $Name" -Completed
}

try{
 $serial.Open();$serial.DiscardInBuffer()
 [void](Command 'grep -q " /tmp tmpfs " /proc/mounts && ! grep -q " /app " /proc/mounts && umask 077 && mkdir /tmp/halowdeck-provision')
 foreach($n in @('settings','web-auth','slot-identities')){
  $p=Join-Path $Provision $n;Send-Helper $p "/tmp/halowdeck-provision/$n" ((Get-FileHash -LiteralPath $p -Algorithm MD5).Hash.ToLowerInvariant())
 }
 [void](Command 'chmod 700 /tmp/halowdeck-provision && chmod 600 /tmp/halowdeck-provision/settings /tmp/halowdeck-provision/web-auth /tmp/halowdeck-provision/slot-identities')
 Write-Host 'PASS: owner provisioning files staged in RAM only; no flash written.'
}finally{if($serial.IsOpen){$serial.Close()};$serial.Dispose()}
