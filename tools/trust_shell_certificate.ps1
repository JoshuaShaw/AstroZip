param(
    [Parameter(Mandatory = $true)][string]$certificate_path,
    [Parameter(Mandatory = $true)][ValidatePattern('^[0-9A-Fa-f]{40}$')][string]$expected_thumbprint
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$certificate = $null
$store = $null

# Elevate only the narrowly scoped trust of the exact public development signing certificate.
try {
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = New-Object Security.Principal.WindowsPrincipal($identity)
    if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        throw 'Administrator permission is required for LocalMachine\TrustedPeople.'
    }
    $certificate_path = (Resolve-Path -LiteralPath $certificate_path).Path
    $certificate = [Security.Cryptography.X509Certificates.X509Certificate2]::new($certificate_path)
    if ($certificate.Thumbprint -ne $expected_thumbprint -or
        $certificate.Subject -ne 'CN=AstroZip Local Shell' -or
        $certificate.Issuer -ne $certificate.Subject -or $certificate.HasPrivateKey) {
        throw 'This is not the expected public AstroZip development certificate.'
    }
    if ($certificate.NotBefore -gt (Get-Date) -or $certificate.NotAfter -lt (Get-Date)) {
        throw 'The development signing certificate is not currently valid.'
    }
    $usage_ok = $false
    $constraints_ok = $false
    foreach ($extension in $certificate.Extensions) {
        if ($extension.Oid.Value -eq '2.5.29.37') {
            $usage = [Security.Cryptography.X509Certificates.X509EnhancedKeyUsageExtension]::new($extension, $false)
            foreach ($oid in $usage.EnhancedKeyUsages) {
                if ($oid.Value -eq '1.3.6.1.5.5.7.3.3') { $usage_ok = $true }
            }
        }
        if ($extension.Oid.Value -eq '2.5.29.19') {
            $constraints = [Security.Cryptography.X509Certificates.X509BasicConstraintsExtension]::new($extension, $false)
            $constraints_ok = -not $constraints.CertificateAuthority
        }
    }
    if (-not $usage_ok -or -not $constraints_ok) {
        throw 'Only a non-CA code-signing certificate may be installed by this helper.'
    }
    # Use TrustedPeople, never Trusted Root; import only the already validated public certificate object.
    $store = [Security.Cryptography.X509Certificates.X509Store]::new(
        [Security.Cryptography.X509Certificates.StoreName]::TrustedPeople,
        [Security.Cryptography.X509Certificates.StoreLocation]::LocalMachine)
    $store.Open([Security.Cryptography.X509Certificates.OpenFlags]::ReadWrite)
    $store.Add($certificate)
    Write-Host 'Trusted the exact AstroZip development certificate in LocalMachine\TrustedPeople.'
} catch {
    Write-Error $_ -ErrorAction Continue
    exit 1
} finally {
    if ($store) { $store.Close() }
    if ($certificate) { $certificate.Dispose() }
}
