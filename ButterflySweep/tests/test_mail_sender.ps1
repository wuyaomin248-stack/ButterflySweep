# Message construction and validation only; this test never instantiates SmtpClient.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\mail_sender.ps1')
$script:checks = 0
function Check([bool]$Condition, [string]$Label) {
    if (-not $Condition) { throw "FAIL: $Label" }
    $script:checks++
}
function Hex([string]$Text) {
    return [BitConverter]::ToString([Text.Encoding]::UTF8.GetBytes($Text)).Replace('-', '').ToLowerInvariant()
}
function ExpectFailure([scriptblock]$Action, [string]$Label) {
    $failed = $false
    try { & $Action } catch { $failed = $true }
    Check $failed $Label
}
$data = [pscustomobject]@{
    sender = 'fixture@qq.com'
    recipient = 'fixture@qq.com'
    code = 'abcdefghijklmnop'
    subjectHex = Hex 'Butterfly test'
    bodyHex = Hex ("line1`nline2 " + [char]0x95ea + [char]0x5149)
}
$message = New-ButterflyMessage $data
try {
    Check ($message.From.Address -eq $message.To[0].Address) 'self-send address'
    Check ($message.Subject -eq 'Butterfly test') 'subject bytes'
    Check ($message.Body -eq ("line1`nline2 " + [char]0x95ea + [char]0x5149)) 'UTF-8 multiline Chinese body'
    Check ($message.SubjectEncoding.WebName -eq 'utf-8' -and $message.BodyEncoding.WebName -eq 'utf-8') 'UTF-8 headers and body'
    Check (-not $message.IsBodyHtml) 'plain text'
} finally { $message.Dispose() }
$data.recipient = 'receiver@example.com'
$message = New-ButterflyMessage $data
try { Check ($message.To[0].Address -eq $data.recipient) 'custom recipient' } finally { $message.Dispose() }
foreach ($bad in @('a@qq.com,b@example.com', 'Name <a@qq.com>', "a@qq.com`r`nBcc:b@example.com", '')) {
    $data.recipient = $bad
    ExpectFailure { $m = New-ButterflyMessage $data; $m.Dispose() } 'recipient rejects list/display/control/empty'
}
$data.recipient = 'fixture@qq.com'
$data.sender = 'fixture@example.com'
ExpectFailure { $m = New-ButterflyMessage $data; $m.Dispose() } 'QQ sender required'
$data.sender = 'fixture@qq.com'
$data.code = 'password'
ExpectFailure { $m = New-ButterflyMessage $data; $m.Dispose() } 'authorization code length'
$data.code = 'abcdefghijklmnop'
$data.subjectHex = Hex "hello`r`nBcc:b@example.com"
ExpectFailure { $m = New-ButterflyMessage $data; $m.Dispose() } 'subject header injection'
$data.subjectHex = Hex 'Butterfly test'
$data.bodyHex = 'ff'
ExpectFailure { $m = New-ButterflyMessage $data; $m.Dispose() } 'invalid UTF-8'
$data.bodyHex = '0'
ExpectFailure { $m = New-ButterflyMessage $data; $m.Dispose() } 'odd hexadecimal input'
$data.bodyHex = 'xx'
ExpectFailure { $m = New-ButterflyMessage $data; $m.Dispose() } 'invalid hexadecimal input'
Write-Output "PASS: $script:checks PowerShell/.NET mail message assertions; zero SMTP connections"
