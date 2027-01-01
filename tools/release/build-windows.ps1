param(
    [string]$Version = "0.1.0",
    [switch]$Rebuild
)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
Push-Location $Root
try {
    if ($Rebuild -or -not (Test-Path 'build\melody.exe')) {
        & .\build.bat
        if ($LASTEXITCODE -ne 0) { throw 'build.bat failed' }
    }
    if ($Rebuild -or -not (Test-Path 'chat-app\ws_server.mdyext')) {
        & .\chat-app\build.ps1
        if ($LASTEXITCODE -ne 0) { throw 'chat-app/build.ps1 failed' }
    }

    $OutDir = Join-Path $Root 'build\release'
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

    $Stage = Join-Path $Root ('build\stage-win-' + [guid]::NewGuid().ToString('N'))
    $PayloadRoot = Join-Path $Stage 'payload'
    $BinDir = Join-Path $PayloadRoot 'bin'
    New-Item -ItemType Directory -Path $BinDir, (Join-Path $PayloadRoot 'examples'), (Join-Path $PayloadRoot 'chat-app'), (Join-Path $PayloadRoot 'gemini-web') -Force | Out-Null

    try {
        Copy-Item -LiteralPath 'build\melody.exe' -Destination $BinDir -Force
        if (Test-Path 'build\libcurl-x64.dll') {
            Copy-Item -LiteralPath 'build\libcurl-x64.dll' -Destination $BinDir -Force
        }
        if (Test-Path 'build\tensor.mdyext') {
            Copy-Item -LiteralPath 'build\tensor.mdyext' -Destination $PayloadRoot -Force
        }

        Copy-Item -LiteralPath 'lib', 'LICENSE', 'Readme.MD' -Destination $PayloadRoot -Recurse -Force
        if (Test-Path 'docs-site') {
            Copy-Item -LiteralPath 'docs-site' -Destination $PayloadRoot -Recurse -Force
        }
        Copy-Item -LiteralPath 'examples\hello.mdy', 'examples\features.mdy', 'examples\application.mdy', 'examples\dashboard.mdy', 'examples\ml', 'examples\draft' -Destination (Join-Path $PayloadRoot 'examples') -Recurse -Force

        # Copy chat-app cleanly without local SQLite DBs
        foreach ($f in 'server.mdy', 'store.mdy', 'client.mdy', 'index.html', 'ws_server.mdyext', 'ws_server.c', 'build.ps1', 'README.md') {
            if (Test-Path "chat-app\$f") {
                Copy-Item -LiteralPath "chat-app\$f" -Destination (Join-Path $PayloadRoot "chat-app\$f") -Force
            }
        }

        # Copy gemini-web cleanly NEVER including .env secrets
        foreach ($f in 'server.mdy', 'index.html', 'README.md') {
            if (Test-Path "gemini-web\$f") {
                Copy-Item -LiteralPath "gemini-web\$f" -Destination (Join-Path $PayloadRoot "gemini-web\$f") -Force
            }
        }

        Copy-Item -LiteralPath 'tools\release\windows\install.ps1' -Destination $PayloadRoot -Force
        Copy-Item -LiteralPath 'tools\release\windows\uninstall.ps1' -Destination $PayloadRoot -Force

        $ChatCmd = @('@echo off', 'pushd "%~dp0.." >nul', '"%~dp0melody.exe" run chat-app\server.mdy %*', 'set "RC=%ERRORLEVEL%"', 'popd >nul', 'exit /b %RC%')
        $ChatCmd | Set-Content -LiteralPath (Join-Path $BinDir 'melody-chat.cmd') -Encoding ascii
        $GeminiCmd = @('@echo off', 'pushd "%~dp0.." >nul', '"%~dp0melody.exe" run gemini-web\server.mdy %*', 'set "RC=%ERRORLEVEL%"', 'popd >nul', 'exit /b %RC%')
        $GeminiCmd | Set-Content -LiteralPath (Join-Path $BinDir 'melody-gemini.cmd') -Encoding ascii
        $DraftCmd = @('@echo off', 'pushd "%~dp0.." >nul', '"%~dp0melody.exe" run examples\draft\desktop.mdy %*', 'set "RC=%ERRORLEVEL%"', 'popd >nul', 'exit /b %RC%')
        $DraftCmd | Set-Content -LiteralPath (Join-Path $BinDir 'melody-draft.cmd') -Encoding ascii

        # Smoke test staged runtime before archiving
        & (Join-Path $BinDir 'melody.exe') version | Out-Null
        if ($LASTEXITCODE -ne 0) { throw 'Staged melody.exe version check failed' }
        & (Join-Path $BinDir 'melody.exe') check (Join-Path $PayloadRoot 'chat-app\server.mdy')
        if ($LASTEXITCODE -ne 0) { throw 'Staged chat-app/server.mdy check failed' }

        # 1. Portable Windows ZIP
        $ZipOut = Join-Path $OutDir "Melody-$Version-windows-x64.zip"
        Compress-Archive -Path "$PayloadRoot\*" -DestinationPath $ZipOut -Force

        # 2. Standalone Windows .exe setup via IExpress
        $IexDir = Join-Path $Stage 'iexpress'
        New-Item -ItemType Directory -Path $IexDir -Force | Out-Null
        Copy-Item -LiteralPath $ZipOut -Destination (Join-Path $IexDir 'payload.zip') -Force
        Copy-Item -LiteralPath 'tools\release\windows\install.ps1' -Destination (Join-Path $IexDir 'install.ps1') -Force
        Copy-Item -LiteralPath 'tools\release\windows\setup.cmd' -Destination (Join-Path $IexDir 'setup.cmd') -Force

        $SetupExe = Join-Path $OutDir "Melody-$Version-windows-x64-setup.exe"
        $SedPath = Join-Path $Stage 'melody-setup.sed'
        $SedContent = @"
[Version]
Class=IEXPRESS
SEDVersion=3
[Options]
PackagePurpose=InstallApp
ShowInstallProgramWindow=0
HideExtractAnimation=0
UseLongFileName=1
InsideCompressed=0
CAB_FixedSize=0
CAB_ResvCodeSigning=0
RebootMode=N
InstallPrompt=%InstallPrompt%
DisplayLicense=%DisplayLicense%
FinishMessage=%FinishMessage%
TargetName=$SetupExe
FriendlyName=%FriendlyName%
AppLaunched=%AppLaunched%
PostInstallCmd=%PostInstallCmd%
AdminQuietInstCmd=%AdminQuietInstCmd%
UserQuietInstCmd=%UserQuietInstCmd%
SourceFiles=SourceFiles
[Strings]
InstallPrompt=Install Melody v$Version for Windows (x64)?
DisplayLicense=
FinishMessage=
FriendlyName=Melody v$Version Setup
AppLaunched=cmd.exe /c setup.cmd
PostInstallCmd=<None>
AdminQuietInstCmd=cmd.exe /c setup.cmd /Q
UserQuietInstCmd=cmd.exe /c setup.cmd /Q
FILE0="payload.zip"
FILE1="install.ps1"
FILE2="setup.cmd"
[SourceFiles]
SourceFiles0=$IexDir
[SourceFiles0]
%FILE0%=
%FILE1%=
%FILE2%=
"@
        $SedContent | Set-Content -LiteralPath $SedPath -Encoding ascii
        $proc = Start-Process -FilePath 'iexpress.exe' -ArgumentList @('/N', '/Q', $SedPath) -Wait -PassThru
        if ($proc.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $SetupExe)) {
            throw "IExpress failed (exit $($proc.ExitCode)) to build $SetupExe"
        }

        # 3. VS Code extension VSIX
        $ExtStage = Join-Path $Stage 'vsix'
        New-Item -ItemType Directory -Path (Join-Path $ExtStage 'extension') -Force | Out-Null
        Copy-Item -Path 'editor\vscode\*' -Destination (Join-Path $ExtStage 'extension') -Recurse -Force
        Copy-Item -LiteralPath 'LICENSE' -Destination (Join-Path $ExtStage 'extension') -Force
        Copy-Item -LiteralPath 'editor\extension.vsixmanifest', 'editor\[Content_Types].xml' -Destination $ExtStage -Force
        $VsixZip = Join-Path $Stage 'melody-vsix.zip'
        Compress-Archive -LiteralPath (Join-Path $ExtStage 'extension'), (Join-Path $ExtStage 'extension.vsixmanifest'), (Join-Path $ExtStage '[Content_Types].xml') -DestinationPath $VsixZip -Force
        Copy-Item -LiteralPath $VsixZip -Destination (Join-Path $OutDir "melody-$Version.vsix") -Force

        Write-Host "Built Windows release assets:"
        Write-Host " - $SetupExe"
        Write-Host " - $ZipOut"
        Write-Host " - $(Join-Path $OutDir "melody-$Version.vsix")"
    } finally {
        Remove-Item -LiteralPath $Stage -Recurse -Force -ErrorAction SilentlyContinue
    }
} finally {
    Pop-Location
}
