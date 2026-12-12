param([ValidateSet('Debug', 'Release')][string]$Configuration = 'Debug')
$ErrorActionPreference = 'Stop'
$buildDir = Join-Path $PSScriptRoot 'build'
$cache = Join-Path $buildDir 'CMakeCache.txt'
if (-not (Test-Path -LiteralPath $cache -PathType Leaf)) {
    Write-Output 'There is no configured build to clean.'
    exit 0
}
$entry = Get-Content -LiteralPath $cache | Where-Object { $_.StartsWith('CMAKE_HOME_DIRECTORY:INTERNAL=') }
$expected = 'CMAKE_HOME_DIRECTORY:INTERNAL=' + $PSScriptRoot.Replace('\', '/')
if ($entry -ne $expected) { Write-Error 'The build directory belongs to another source tree.' }
$cmake = (Get-Command cmake -CommandType Application).Source
& $cmake --build $buildDir --config $Configuration --target clean
exit $LASTEXITCODE
