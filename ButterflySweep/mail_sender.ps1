# Windows PowerShell 5.1 / .NET Framework; no module installation or external relay.
Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

function ConvertFrom-NoticeHex([string]$Value) {
    if ($Value.Length -gt 4096 -or $Value.Length % 2 -ne 0 -or $Value -notmatch '\A[0-9a-fA-F]+\z') {
        throw 'Invalid notice text'
    }
    $bytes = New-Object byte[] ($Value.Length / 2)
    for ($i = 0; $i -lt $bytes.Length; $i++) {
        $bytes[$i] = [Convert]::ToByte($Value.Substring($i * 2, 2), 16)
    }
    $utf8 = New-Object Text.UTF8Encoding($false, $true)
    return $utf8.GetString($bytes)
}

function New-ButterflyMessage($Data) {
    foreach ($name in @('sender', 'recipient')) {
        $value = [string]$Data.$name
        if ($value.Length -gt 127 -or $value -notmatch '\A[a-zA-Z0-9._+\-]+@[a-zA-Z0-9.\-]+\z') {
            throw 'Invalid email address'
        }
        $address = New-Object Net.Mail.MailAddress($value)
        if ($address.Address -ne $value) { throw 'Expected one plain email address' }
    }
    if ($Data.sender -notmatch '(?i)@(qq\.com|vip\.qq\.com|foxmail\.com)\z' -or
        $Data.code -notmatch '\A[a-zA-Z0-9]{16}\z') { throw 'Invalid QQ SMTP configuration' }
    $subject = ConvertFrom-NoticeHex ([string]$Data.subjectHex)
    $body = ConvertFrom-NoticeHex ([string]$Data.bodyHex)
    if ($subject.IndexOfAny([char[]]"`r`n") -ge 0) { throw 'Invalid email subject' }
    $message = New-Object Net.Mail.MailMessage
    try {
        $message.From = New-Object Net.Mail.MailAddress([string]$Data.sender)
        $message.To.Add([string]$Data.recipient)
        $message.SubjectEncoding = [Text.Encoding]::UTF8
        $message.BodyEncoding = [Text.Encoding]::UTF8
        $message.Subject = $subject
        $message.Body = $body
        $message.IsBodyHtml = $false
        return $message
    } catch {
        $message.Dispose()
        throw
    }
}

# Dot-sourcing exposes message validation to offline tests without opening a connection.
if ($MyInvocation.InvocationName -ne '.') {
    $message = $null
    $client = $null
    try {
        $inputJson = [Console]::In.ReadToEnd()
        if ($inputJson.Length -gt 8192) { throw 'Notice is too large' }
        $data = ConvertFrom-Json -InputObject $inputJson
        $message = New-ButterflyMessage $data
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        $client = New-Object Net.Mail.SmtpClient('smtp.qq.com', 587)
        $client.EnableSsl = $true
        $client.UseDefaultCredentials = $false
        $client.DeliveryMethod = [Net.Mail.SmtpDeliveryMethod]::Network
        $client.Timeout = 15000
        $client.Credentials = New-Object Net.NetworkCredential([string]$data.sender, [string]$data.code)
        $client.Send($message)
        exit 0
    } catch [Net.Mail.SmtpException] {
        exit 2
    } catch {
        exit 3
    } finally {
        if ($client) { $client.Dispose() }
        if ($message) { $message.Dispose() }
    }
}
