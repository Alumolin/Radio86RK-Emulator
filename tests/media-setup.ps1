$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$engine = (Get-Process -Id $PID).Path
$root = Join-Path ([IO.Path]::GetTempPath()) ('rk86-' + [guid]::NewGuid().ToString('N'))
$portable = Join-Path $root 'Radio 86RK'
$scripts = Join-Path $portable 'scripts'
$installer = Join-Path $scripts 'Prepare-Media.ps1'
$source = Join-Path $root 'fixture'
$caller = Join-Path $root 'launch directory'
$relativeFile = 'rom/test.bin'

function Run-Installer([string[]]$Options = @()) {
    & $engine -NoLogo -NoProfile -ExecutionPolicy Bypass -File $installer @Options
    if ($LASTEXITCODE -ne 0) { throw "Prepare-Media.ps1 exited with code $LASTEXITCODE" }
}

function Assert-Installed([string]$Folder) {
    $file = Join-Path $Folder $relativeFile
    if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $hash) {
        throw "Expected the fixture in $Folder"
    }
}

try {
    [void][IO.Directory]::CreateDirectory($scripts)
    [void][IO.Directory]::CreateDirectory($caller)
    [void][IO.Directory]::CreateDirectory((Join-Path $source 'rom'))
    Copy-Item -LiteralPath (Join-Path $repo 'scripts/Prepare-Media.ps1') -Destination $installer
    $fixture = Join-Path $source $relativeFile
    [IO.File]::WriteAllBytes($fixture, [byte[]](1, 2, 3))
    $hash = (Get-FileHash -LiteralPath $fixture -Algorithm SHA256).Hash
    $asset = @{path=$relativeFile; bytes=3; sha256=$hash; url='urn:rk86:offline-test'}
    ConvertTo-Json -InputObject @($asset) | Set-Content -LiteralPath (Join-Path $scripts 'media.json') -Encoding Ascii

    Push-Location -LiteralPath $caller
    try {
        # An unrelated working directory models running from a shortcut or another drive.
        Run-Installer -Options @('-FromDirectory', $source)
        Assert-Installed $portable
        # Same -File invocation as the shipped CMD. The existing file keeps the test offline.
        Run-Installer
        Assert-Installed $portable
        Run-Installer -Options @('-Destination', 'custom folder', '-FromDirectory', $source)
        Assert-Installed (Join-Path $caller 'custom folder')
        if (Test-Path -LiteralPath (Join-Path $caller 'rom')) { throw 'Installed into the working directory' }
    } finally { Pop-Location }
} finally {
    if (Test-Path -LiteralPath $root) { Remove-Item -LiteralPath $root -Recurse -Force }
}
