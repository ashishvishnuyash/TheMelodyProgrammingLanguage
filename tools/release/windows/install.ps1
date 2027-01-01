param(
    [string]$Prefix = "",
    [switch]$NoPath,
    [switch]$NoShortcuts,
    [switch]$NoRegistry,
    [switch]$Quiet,
    [switch]$NoPause
)

$ErrorActionPreference = 'Stop'
$Version = '0.1.0'
$InstallerDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$PayloadZip = Join-Path $InstallerDir 'payload.zip'

function Test-IsAdmin {
    $id = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = New-Object Security.Principal.WindowsPrincipal($id)
    return $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

if (-not $Prefix) {
    if (Test-IsAdmin) {
        $Prefix = Join-Path $env:ProgramFiles 'Melody'
    } else {
        $Prefix = Join-Path $env:LOCALAPPDATA 'Programs\Melody'
    }
}

$Scope = if ($Prefix -like "$env:ProgramFiles*" -or $Prefix -like "${env:ProgramFiles(x86)}*") { 'Machine' } else { 'User' }
if ($Scope -eq 'Machine' -and -not (Test-IsAdmin)) {
    throw "Installing to '$Prefix' requires Administrator privileges. Re-run elevated or choose a user directory."
}

if (-not $Quiet) {
    Write-Host "Installing Melody v$Version to $Prefix ..."
}

New-Item -ItemType Directory -Path $Prefix -Force | Out-Null

if (Test-Path -LiteralPath $PayloadZip) {
    Expand-Archive -LiteralPath $PayloadZip -DestinationPath $Prefix -Force
} else {
    foreach ($item in 'bin', 'lib', 'examples', 'chat-app', 'gemini-web', 'docs-site', 'LICENSE', 'uninstall.ps1', 'Uninstall.cmd') {
        $src = Join-Path $InstallerDir $item
        if (Test-Path -LiteralPath $src) {
            Copy-Item -LiteralPath $src -Destination $Prefix -Recurse -Force
        }
    }
}

$BinDir = Join-Path $Prefix 'bin'
$MelodyExe = Join-Path $BinDir 'melody.exe'
if (-not (Test-Path -LiteralPath $MelodyExe)) {
    throw "Installation payload is missing $MelodyExe"
}

# Ensure wrapper scripts exist for bundled apps regardless of caller CWD
$ChatCmd = @('@echo off', 'pushd "%~dp0.." >nul', '"%~dp0melody.exe" run chat-app\server.mdy %*', 'set "RC=%ERRORLEVEL%"', 'popd >nul', 'exit /b %RC%')
$ChatCmd | Set-Content -LiteralPath (Join-Path $BinDir 'melody-chat.cmd') -Encoding ascii

$GeminiCmd = @('@echo off', 'pushd "%~dp0.." >nul', '"%~dp0melody.exe" run gemini-web\server.mdy %*', 'set "RC=%ERRORLEVEL%"', 'popd >nul', 'exit /b %RC%')
$GeminiCmd | Set-Content -LiteralPath (Join-Path $BinDir 'melody-gemini.cmd') -Encoding ascii

$DraftCmd = @('@echo off', 'pushd "%~dp0.." >nul', '"%~dp0melody.exe" run examples\draft\desktop.mdy %*', 'set "RC=%ERRORLEVEL%"', 'popd >nul', 'exit /b %RC%')
$DraftCmd | Set-Content -LiteralPath (Join-Path $BinDir 'melody-draft.cmd') -Encoding ascii

$UninstallCmd = @(
    '@echo off',
    'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0uninstall.ps1"'
)
$UninstallCmd | Set-Content -LiteralPath (Join-Path $Prefix 'Uninstall.cmd') -Encoding ascii

# Add bin directory to PATH
if (-not $NoPath) {
    $curPath = [Environment]::GetEnvironmentVariable('Path', $Scope)
    $parts = @()
    if ($curPath) {
        $parts = $curPath -split ';' | Where-Object { $_ -and ($_.TrimEnd('\') -ine $BinDir.TrimEnd('\')) }
    }
    $newPath = ($parts + $BinDir) -join ';'
    [Environment]::SetEnvironmentVariable('Path', $newPath, $Scope)
}

# Start Menu shortcuts
if (-not $NoShortcuts) {
    $StartRoot = if ($Scope -eq 'Machine') {
        Join-Path $env:ProgramData 'Microsoft\Windows\Start Menu\Programs\Melody'
    } else {
        Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\Melody'
    }
    New-Item -ItemType Directory -Path $StartRoot -Force | Out-Null
    $shell = New-Object -ComObject WScript.Shell

    $s1 = $shell.CreateShortcut((Join-Path $StartRoot 'Melody REPL.lnk'))
    $s1.TargetPath = $MelodyExe
    $s1.WorkingDirectory = $env:USERPROFILE
    $s1.Description = 'Melody Interactive REPL'
    $s1.Save()

    $s2 = $shell.CreateShortcut((Join-Path $StartRoot 'Melody Chat (WebSocket).lnk'))
    $s2.TargetPath = Join-Path $BinDir 'melody-chat.cmd'
    $s2.WorkingDirectory = $Prefix
    $s2.Description = 'Start Melody Real-Time WebSocket Chat'
    $s2.Save()

    $docsIndex = Join-Path $Prefix 'docs-site\index.html'
    if (Test-Path -LiteralPath $docsIndex) {
        $s3 = $shell.CreateShortcut((Join-Path $StartRoot 'Melody Documentation.lnk'))
        $s3.TargetPath = $docsIndex
        $s3.Description = 'Open Melody Offline Documentation'
        $s3.Save()
    }

    $s4 = $shell.CreateShortcut((Join-Path $StartRoot 'Uninstall Melody.lnk'))
    $s4.TargetPath = Join-Path $Prefix 'Uninstall.cmd'
    $s4.WorkingDirectory = $Prefix
    $s4.Description = 'Uninstall Melody'
    $s4.Save()
}

# Register Add/Remove Programs uninstall metadata
if (-not $NoRegistry) {
    $ArpBase = if ($Scope -eq 'Machine') { 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Melody' } else { 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Melody' }
    New-Item -Path $ArpBase -Force | Out-Null
    $totalBytes = (Get-ChildItem -LiteralPath $Prefix -Recurse -File | Measure-Object -Property Length -Sum).Sum
    $sizeKb = [int][Math]::Max(1, [Math]::Round($totalBytes / 1024))
    Set-ItemProperty -LiteralPath $ArpBase -Name 'DisplayName' -Value "Melody Programming Language v$Version"
    Set-ItemProperty -LiteralPath $ArpBase -Name 'DisplayVersion' -Value $Version
    Set-ItemProperty -LiteralPath $ArpBase -Name 'Publisher' -Value 'Melody Programming Language'
    Set-ItemProperty -LiteralPath $ArpBase -Name 'InstallLocation' -Value $Prefix
    Set-ItemProperty -LiteralPath $ArpBase -Name 'UninstallString' -Value "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$Prefix\uninstall.ps1`" -Prefix `"$Prefix`" -Quiet"
    Set-ItemProperty -LiteralPath $ArpBase -Name 'EstimatedSize' -Value $sizeKb -Type DWord
    Set-ItemProperty -LiteralPath $ArpBase -Name 'NoModify' -Value 1 -Type DWord
    Set-ItemProperty -LiteralPath $ArpBase -Name 'NoRepair' -Value 1 -Type DWord
}

# Verify installed binary
$verOut = & $MelodyExe version 2>&1
if ($LASTEXITCODE -ne 0) {
    throw "Installed melody.exe check failed: $verOut"
}

if (-not $Quiet) {
    Write-Host "Successfully installed $verOut to $Prefix"
    Write-Host "Open a new terminal and run: melody version"
    if (-not $NoPause) {
        Read-Host 'Press Enter to close'
    }
}
