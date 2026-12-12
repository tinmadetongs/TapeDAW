param(
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Debug',
    [string]$Generator,
    [switch]$Asio,
    [string]$LogPath
)
$ErrorActionPreference = 'Stop'
$cmake = (Get-Command cmake -CommandType Application).Source
$buildDir = Join-Path $PSScriptRoot 'build'
if ($LogPath) {
    $LogPath = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($LogPath)
    Set-Content -LiteralPath $LogPath -Value "TapeDAW $Configuration build"
}

function Invoke-BuildStep([string[]]$Arguments) {
    if ($LogPath) {
        $ErrorActionPreference = 'Continue'
        & $cmake @Arguments 2>&1 | Tee-Object -FilePath $LogPath -Append
    } else {
        & $cmake @Arguments
    }
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

$configure = @('-S', $PSScriptRoot, '-B', $buildDir,
               '-A', 'x64', '-DBUILD_TESTING=ON', '-DTAPEDAW_BUILD_APP=ON')
$asioOption = if ($Asio) { 'ON' } else { 'OFF' }
$configure += "-DTAPEDAW_ENABLE_ASIO=$asioOption"
if ($Generator) { $configure += @('-G', $Generator) }
Invoke-BuildStep -Arguments $configure
Invoke-BuildStep -Arguments @('--build', $buildDir, '--config', $Configuration, '--parallel')
exit 0
