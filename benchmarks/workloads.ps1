# Windows process metrics. Each data row is one run including process startup.
$ErrorActionPreference = 'Stop'
function Measure-MelodyProgram($file, $arguments, $expected) {
    $options = [Diagnostics.ProcessStartInfo]::new($file)
    $options.UseShellExecute = $false
    $options.CreateNoWindow = $true
    $options.RedirectStandardOutput = $true
    foreach ($item in $arguments) { $options.ArgumentList.Add($item) }
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $process = [Diagnostics.Process]::Start($options)
    $read = $process.StandardOutput.ReadToEndAsync()
    $peak = 0
    while (!$process.HasExited) {
        $process.Refresh()
        $peak = [math]::Max($peak,[long]$process.PeakWorkingSet64)
        $null = $process.WaitForExit(1)
    }
    $actual = $read.Result.Trim()
    $process.WaitForExit()
    $clock.Stop()
    if ($process.ExitCode -or $actual -ne $expected) { throw "Unexpected result $actual, expected $expected" }
    $process.Dispose()
    [PSCustomObject]@{TimeMs=[math]::Round($clock.Elapsed.TotalMilliseconds,2);PeakMiB=[math]::Round($peak/1MB,2)}
}
$exe = (Resolve-Path build/melody.exe).Path
foreach ($case in @(@('collections','312775000'),@('allocation','1250025000'),@('json','280000'))) {
    $name,$expected = $case
    $source = "benchmarks/$name.mdy"
    $result = Measure-MelodyProgram $exe @($source) $expected
    Write-Output "$name interpreter $result"
    if ($name -eq 'json') { continue }
    $out = "build/workload-$name.exe"
    $build = Measure-MelodyProgram $exe @('build',$source,'-o',$out) ''
    $native = Measure-MelodyProgram (Resolve-Path $out).Path @() $expected
    Write-Output "$name build $build native $native"
}
