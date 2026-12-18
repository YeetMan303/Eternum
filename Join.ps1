$Address = Read-Host 'Host IPv4 address'
$Parsed = $null
if (![System.Net.IPAddress]::TryParse($Address,[ref]$Parsed) -or $Parsed.AddressFamily -ne 'InterNetwork') { throw 'Invalid IPv4 address' }
& "$PSScriptRoot\Play Eternum.cmd" "$($Parsed.IPAddressToString):7777"
