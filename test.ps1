param(
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Debug',
    [string]$LogPath
)
$ErrorActionPreference = 'Stop'
$ctest = (Get-Command ctest -CommandType Application).Source
$cmake = (Get-Command cmake -CommandType Application).Source
$buildDir = Join-Path $PSScriptRoot 'build'
if (-not (Test-Path -LiteralPath (Join-Path $buildDir 'CTestTestfile.cmake') -PathType Leaf)) {
    Write-Error 'Run build.ps1 before running the tests.'
}
& $cmake --build $buildDir --config $Configuration --target TapeStateTests TapeAudioTests --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$testArgs = @('--test-dir', $buildDir, '-C', $Configuration, '--output-on-failure', '--no-tests=error')
if ($LogPath) {
    $LogPath = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($LogPath)
    $testArgs += @('--output-log', $LogPath)
}
& $ctest @testArgs
exit $LASTEXITCODE
