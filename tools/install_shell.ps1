param(
    [string]$app_dir = $PSScriptRoot,
    [ValidateSet('Install', 'Remove', 'Build')][string]$mode = 'Install'
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# Import an inbox Windows module by absolute manifest path, even with an inherited PSModulePath.
function import_windows_module([string]$module_name) {
    $module_path = Join-Path (Join-Path $PSHOME 'Modules') "$module_name\$module_name.psd1"
    if (-not (Test-Path -LiteralPath $module_path -PathType Leaf)) {
        throw "Required Windows PowerShell module is missing: $module_path"
    }
    Import-Module -Name $module_path -Global -ErrorAction Stop
}


# Resolve Windows SDK signing and package tools from the installed SDK, never the selected input directory.
function get_sdk_tool([string]$tool_name) {
    $kit_root = (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots').KitsRoot10
    $candidates = Get-ChildItem -LiteralPath (Join-Path $kit_root 'bin') -Directory |
        Where-Object { $_.Name -match '^10\.[0-9.]+$' } |
        Sort-Object { [version]$_.Name } -Descending
    foreach ($candidate in $candidates) {
        $tool_path = Join-Path $candidate.FullName "x64\$tool_name"
        if (Test-Path -LiteralPath $tool_path -PathType Leaf) { return $tool_path }
    }
    throw "Windows SDK tool $tool_name was not found. Install the Windows SDK with VS Build Tools."
}


# Remove only this application's old traditional menu keys, keeping other applications untouched.
function remove_old_menus([string]$directory) {
    $owner_path = Join-Path $directory 'astrozip_gui.exe'
    $keys = @('Directory\shell\AstroZip.Compress', 'Directory\shell\AstroZip.Decompress')
    foreach ($extension in @('.fits','.fit','.fts','.ser','.avi','.xisf','.tif','.tiff','.az')) {
        $keys += "SystemFileAssociations\$extension\shell\AstroZip.Compress"
        $keys += "SystemFileAssociations\$extension\shell\AstroZip.Decompress"
    }
    foreach ($key in $keys) {
        $location = "HKCU:\Software\Classes\$key"
        if (Test-Path -LiteralPath $location) {
            $properties = Get-ItemProperty -LiteralPath $location
            if ($properties.PSObject.Properties['AstroZipOwner'] -and
                [string]::Equals($properties.AstroZipOwner, $owner_path, [StringComparison]::OrdinalIgnoreCase)) {
                Remove-Item -LiteralPath $location -Recurse -Force
            }
        }
    }
}


# Build a locally signed sparse identity package and register it only for the current user.
try {
    if ($env:OS -ne 'Windows_NT' -or $PSVersionTable.PSEdition -eq 'Core') {
        throw 'Run this script with Windows PowerShell (powershell.exe), not pwsh.'
    }
    # Repair only this installer's process environment, not the user's saved settings.
    $windows_modules = Join-Path $PSHOME 'Modules'
    $env:PSModulePath = $windows_modules + [IO.Path]::PathSeparator + $env:PSModulePath
    if ($mode -ne 'Remove') {
        import_windows_module 'Microsoft.PowerShell.Security'
        if (-not (Get-PSDrive -Name Cert -ErrorAction SilentlyContinue)) {
            throw 'The Windows Certificate provider did not create Cert: after loading Microsoft.PowerShell.Security.'
        }
        import_windows_module 'PKI'
    }
    if ($mode -ne 'Build') {
        import_windows_module 'Appx'
    }
    $app_dir = (Resolve-Path -LiteralPath $app_dir).Path
    $package_name = 'AstroZip.Shell'
    if ($mode -eq 'Remove') {
        Get-AppxPackage -Name $package_name | Remove-AppxPackage
        remove_old_menus $app_dir
        Write-Host 'AstroZip Explorer menu removed. The app and local signing certificate are retained.'
        exit 0
    }
    foreach ($file_name in @('astrozip.exe','astrozip_gui.exe','astrozip_shell.dll','shell_package\AppxManifest.xml')) {
        if (-not (Test-Path -LiteralPath (Join-Path $app_dir $file_name) -PathType Leaf)) {
            throw "Required build output is missing: $file_name"
        }
    }
    $make_appx = get_sdk_tool 'makeappx.exe'
    $sign_tool = get_sdk_tool 'signtool.exe'
    $other_windows = Get-Process -Name astrozip_gui -ErrorAction SilentlyContinue | Where-Object {
        $_.Path -and [string]::Equals($_.Path, (Join-Path $app_dir 'astrozip_gui.exe'), [StringComparison]::OrdinalIgnoreCase)
    }
    if ($other_windows) { throw 'Close the remaining AstroZip GUI windows, then run this installer again.' }
    $package_directory = Join-Path $app_dir 'shell_package'
    $package_path = Join-Path $app_dir 'AstroZip.Shell.msix'
    & $make_appx pack /o /d $package_directory /nv /p $package_path
    if ($LASTEXITCODE -ne 0) { throw "MakeAppx failed: $LASTEXITCODE" }
    $certificate = Get-ChildItem Cert:\CurrentUser\My | Where-Object {
        $_.Subject -eq 'CN=AstroZip Local Shell' -and $_.HasPrivateKey -and
        $_.NotAfter -gt (Get-Date).AddDays(7) -and $_.FriendlyName -eq 'AstroZip local shell development'
    } | Sort-Object NotAfter -Descending | Select-Object -First 1
    if (-not $certificate) {
        $certificate = New-SelfSignedCertificate -Type Custom -Subject 'CN=AstroZip Local Shell' `
            -FriendlyName 'AstroZip local shell development' -KeyUsage DigitalSignature `
            -KeyAlgorithm RSA -KeyLength 2048 -HashAlgorithm SHA256 `
            -CertStoreLocation Cert:\CurrentUser\My -NotAfter (Get-Date).AddYears(5) `
            -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3','2.5.29.19={text}')
    }
    & $sign_tool sign /fd SHA256 /s My /sha1 $certificate.Thumbprint $package_path
    if ($LASTEXITCODE -ne 0) { throw "SignTool failed: $LASTEXITCODE" }
    if ($mode -eq 'Build') {
        Write-Host "Local development package built: $package_path"
        exit 0
    }
    # MSIX deployment on the local machine requires this signing certificate in machine trust.
    $public_certificate = Join-Path $app_dir 'AstroZip.Shell.local.cer'
    Export-Certificate -Cert $certificate -FilePath $public_certificate -Force | Out-Null
    $machine_trust_path = "Cert:\LocalMachine\TrustedPeople\$($certificate.Thumbprint)"
    if (-not (Test-Path -LiteralPath $machine_trust_path)) {
        $trust_helper = Join-Path $PSScriptRoot 'trust_shell_certificate.ps1'
        if (-not (Test-Path -LiteralPath $trust_helper -PathType Leaf)) {
            throw "Trust helper is missing: $trust_helper"
        }
        Write-Host 'Windows requires LocalMachine\TrustedPeople for this development MSIX.'
        Write-Host 'A UAC prompt will request permission to trust this exact public signing certificate.'
        Write-Host 'The helper does not change Trusted Root or export any private key.'
        Write-Host "Certificate thumbprint: $($certificate.Thumbprint)"
        $arguments = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
            ('"' + $trust_helper + '"'), '-certificate_path', ('"' + $public_certificate + '"'),
            '-expected_thumbprint', $certificate.Thumbprint)
        $trust_process = Start-Process -FilePath (Join-Path $PSHOME 'powershell.exe') `
            -ArgumentList $arguments -Verb RunAs -Wait -PassThru
        if ($trust_process.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $machine_trust_path)) {
            throw 'Machine trust was not installed. Installation stopped; no root certificate was added.'
        }
    }
    Get-AppxPackage -Name $package_name | Remove-AppxPackage
    Add-AppxPackage -Path $package_path -ExternalLocation $app_dir
    remove_old_menus $app_dir
    Write-Host 'Installed: right-click a file or folder -> AstroZip -> four actions.'
    Write-Host 'If Explorer has cached the old menu, sign out and back in. Do not move the installed folder.'
} catch {
    Write-Error $_ -ErrorAction Continue
    exit 1
}
