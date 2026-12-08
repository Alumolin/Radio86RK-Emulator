[CmdletBinding()]
param(
    [string]$Destination,
    [string]$FromDirectory,
    [switch]$Diagnostics
)
$ErrorActionPreference = 'Stop'
# Resolve the script's location after parameter binding in Windows PowerShell.
$scriptDirectory = [IO.Path]::GetDirectoryName($MyInvocation.MyCommand.Path)
if ([string]::IsNullOrEmpty($Destination)) {
    $Destination = [IO.Path]::GetDirectoryName($scriptDirectory)
}
$Destination = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Destination)
$manifest = Get-Content -LiteralPath (Join-Path $scriptDirectory 'media.json') -Raw | ConvertFrom-Json
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
foreach ($asset in $manifest) {
    if ($asset.path.StartsWith('diagnostics/') -and -not $Diagnostics) { continue }
    $target = Join-Path $Destination $asset.path
    if (Test-Path -LiteralPath $target) {
        $hash = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
        if ($hash -eq $asset.sha256) { Write-Host "Ready: $($asset.path)"; continue }
        # The previous release contains the active 1024-byte half of this font.
        if ($asset.path -eq 'rom/font.bin' -and (Get-Item -LiteralPath $target).Length -eq 1024 -and $hash -eq '7b6de06f0b96adf19a08d770a01dc2ebf9923eae225d4cf43da47ddb70f55d18') {continue}
        Write-Warning "Existing local file kept: $target"
        continue
    }
    $folder = Split-Path -Parent $target
    [void][IO.Directory]::CreateDirectory($folder)
    $temp = Join-Path $folder ([IO.Path]::GetRandomFileName())
    try {
        if ($FromDirectory) { Copy-Item -LiteralPath (Join-Path $FromDirectory $asset.path) -Destination $temp }
        else { Invoke-WebRequest -UseBasicParsing -Uri $asset.url -OutFile $temp -TimeoutSec 60 }
        if ((Get-Item -LiteralPath $temp).Length -ne $asset.bytes -or
            (Get-FileHash -LiteralPath $temp -Algorithm SHA256).Hash -ne $asset.sha256) {
            throw "File integrity check failed: $($asset.path)"
        }
        [IO.File]::Move($temp, $target)
        Write-Host "Installed: $($asset.path)"
    } finally {
        if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Force }
    }
}
Write-Host 'Ready. Start Radio86RK.exe.'
