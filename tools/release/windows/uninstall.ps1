param(
    [string]$Prefix = "",
    [switch]$NoPath,
    [switch]$NoRegistry,
    [switch]$Quiet
)

$ErrorActionPreference = 'Stop'

if (-not $Prefix) {
    $Prefix = Split-Path -Parent $MyInvocation.MyCommand.Path
}
$Prefix = $Prefix.Trim('"').TrimEnd('\')
$BinDir = Join-Path $Prefix 'bin'
$Scope = if ($Prefix -like "$env:ProgramFiles*" -or $Prefix -like "${env:ProgramFiles(x86)}*") { 'Machine' } else { 'User' }

# Remove BinDir from PATH
if (-not $NoPath) {
    $curPath = [Environment]::GetEnvironmentVariable('Path', $Scope)
    if ($curPath) {
        $kept = $curPath -split ';' | Where-Object { $_ -and ($_.TrimEnd('\') -ine $BinDir.TrimEnd('\')) }
        [Environment]::SetEnvironmentVariable('Path', ($kept -join ';'), $Scope)
    }
}

# Remove Start Menu shortcuts
$StartRoot = if ($Scope -eq 'Machine') {
    Join-Path $env:ProgramData 'Microsoft\Windows\Start Menu\Programs\Melody'
} else {
    Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\Melody'
}
if (-not $NoRegistry -and (Test-Path -LiteralPath $StartRoot)) {
    Remove-Item -LiteralPath $StartRoot -Recurse -Force -ErrorAction SilentlyContinue
}

# Remove Uninstall registry key
$ArpBase = if ($Scope -eq 'Machine') { 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Melody' } else { 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Melody' }
if (-not $NoRegistry -and (Test-Path -LiteralPath $ArpBase)) {
    Remove-Item -LiteralPath $ArpBase -Force -ErrorAction SilentlyContinue
}

# Remove installation folder (escape CWD first, fallback to async cleanup if a binary is locked)
if (Test-Path -LiteralPath $Prefix) {
    $cwd = (Get-Location).Path
    if ($cwd.StartsWith($Prefix, [StringComparison]::OrdinalIgnoreCase)) {
        Set-Location -LiteralPath $env:TEMP
    }
    try {
        Remove-Item -LiteralPath $Prefix -Recurse -Force -ErrorAction Stop
    } catch {
        Start-Process -FilePath 'cmd.exe' -ArgumentList "/c ping -n 2 127.0.0.1 >nul & rmdir /s /q `"$Prefix`"" -WindowStyle Hidden
    }
}

if (-not $Quiet) {
    Write-Host "Uninstalled Melody from $Prefix"
}
