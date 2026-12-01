# Builds the client-only Pak from the installed game and pinned authoring dependencies.
#Requires -Version 7.4
param(
    [string]$StockPak,
    [string]$EngineRoot = (Join-Path $env:ProgramFiles 'Epic Games/UE_4.27'),
    [string]$UAssetApiDll,
    [switch]$ReuseCook,
    [switch]$RuntimeOnly
)

$ErrorActionPreference = 'Stop'
$project = Split-Path $PSScriptRoot -Parent
$engine = Join-Path $EngineRoot 'Engine'
$editor = Join-Path $engine 'Binaries/Win64/UE4Editor-Cmd.exe'
$unrealPak = Join-Path $engine 'Binaries/Win64/UnrealPak.exe'
$uproject = Join-Path $project 'engine/FSD/FSD.uproject'
$mount = 'PlasmaBursterPerformance'
$content = Join-Path $project "engine/FSD/Content/$mount"
$work = Join-Path $project 'agent/codex/work'
$assets = @('BP_PBMSettings','BPL_PBMPerformance','SG_PBMSettings','SM_PBM_Cylinder','M_PBM_Cylinder')
$gui = @('InitSpacerig','InitCave','BP_PBMHub','WBP_PBMSettings')
$particles = @('P_PBM_NoLight','P_PBM_Trimmed','P_PBM_Max')
$stockFolder = 'WeaponsNTools/MicroMissileLauncher'
$stockProjectile = 'PRJ_MicroMissile_PlasmaBurster'

# Match the UAssetAPI binary and Mod Hub editor interfaces used by the original build.
$apiVersion = '1.1.0'
$apiArchiveHash = '0A30748196CBF49FBD64561045B95D39C2160437924E3AA0843FC337E76D8A1E'
$apiDllHash = '4048337707660C7C3D810B37747049C85C228D0ED602112685098047BD59DBAB'
$hubRevision = 'd6ff9fac56abf15937a01824332aa970232768f6'
$hubHashes = [ordered]@{
    IHub = 'C1AB428E26A86336B62D6CAB88DF85BA361863BE688D1E41FB3D8169FF75E069'
    IHubMod = 'F5BDEEB6A9D90D06BCE78CAED4E6F156101D22191C885B5D2965980CD776E7ED'
    IHubPageWidget = '77409B31C25966FEC0CC0E4A334AFC4EB172BB40542BAC3D7436ADA133911A41'
}

# Reads Steam's uninstall entry to resolve installs in any registered library.
function Find-StockPak {
    foreach ($registryRoot in @('HKLM:/SOFTWARE', 'HKLM:/SOFTWARE/WOW6432Node')) {
        $steamApp = Join-Path $registryRoot 'Microsoft/Windows/CurrentVersion/Uninstall/Steam App 548430'
        $install = Get-ItemPropertyValue -LiteralPath $steamApp -Name InstallLocation -ErrorAction SilentlyContinue
        if ($install) {
            $pak = Join-Path $install 'FSD/Content/Paks/FSD-WindowsNoEditor.pak'
            if (Test-Path -LiteralPath $pak -PathType Leaf) { return $pak }
        }
    }
}

# Reuses a valid cached dependency and verifies new downloads before replacing it.
function Save-Dependency([string]$Uri, [string]$Destination, [string]$Hash) {
    if ((Test-Path -LiteralPath $Destination -PathType Leaf) -and (Get-FileHash -LiteralPath $Destination).Hash -eq $Hash) { return }
    $download = "$Destination.download"
    Invoke-WebRequest -Uri $Uri -OutFile $download -TimeoutSec 60
    if ((Get-FileHash -LiteralPath $download).Hash -ne $Hash) { throw "Unexpected download contents from $Uri" }
    Move-Item -LiteralPath $download -Destination $Destination -Force
}

# Retains the tool's diagnostic output beside the build files.
function Invoke-Step([string]$Tool, [string]$Step, [string[]]$Arguments) {
    $log = Join-Path $work "$Step.log"
    & $Tool @Arguments *> $log
    if ($LASTEXITCODE -ne 0) { throw "$Step failed. See $log" }
}

if (!$StockPak) { $StockPak = Find-StockPak }
if (!$StockPak -or !(Test-Path -LiteralPath $StockPak -PathType Leaf)) {
    throw 'The stock Deep Rock Galactic Pak was not found. Pass its path with -StockPak.'
}
$StockPak = (Resolve-Path -LiteralPath $StockPak).Path
$null = New-Item -ItemType Directory -Force -Path $work
if (!$UAssetApiDll) {
    $apiCache = Join-Path $work "dependencies/UAssetAPI-$apiVersion"
    $UAssetApiDll = Join-Path $apiCache 'UAssetAPI.dll'
    if (!(Test-Path -LiteralPath $UAssetApiDll -PathType Leaf) -or (Get-FileHash -LiteralPath $UAssetApiDll).Hash -ne $apiDllHash) {
        $null = New-Item -ItemType Directory -Force -Path $apiCache
        $archiveName = "UAssetAPI-v$apiVersion.zip"
        $archive = Join-Path $apiCache $archiveName
        Save-Dependency "https://github.com/atenfyr/UAssetAPI/releases/download/v$apiVersion/$archiveName" $archive $apiArchiveHash
        Expand-Archive -LiteralPath $archive -DestinationPath $apiCache -Force
    }
}
$api = (Resolve-Path -LiteralPath $UAssetApiDll).Path

$common = @($uproject, '-unattended', '-nullrhi', '-nosplash', '-nosound', '-nocrashreports')
$cookedRoot = Join-Path $work 'Cooked'
$cooked = Join-Path $cookedRoot "FSD/Content/$mount"
if (!$ReuseCook) {
    if (!$RuntimeOnly) {
        $devkit = Join-Path (Split-Path $content) '_ModHub'
        $null = New-Item -ItemType Directory -Force -Path $devkit
        foreach ($name in $hubHashes.Keys) {
            $filename = "$name.uasset"
            Save-Dependency "https://raw.githubusercontent.com/trumank/drg-mods/$hubRevision/Content/_ModHub/$filename" `
                (Join-Path $devkit $filename) $hubHashes[$name]
        }
    }
    $null = New-Item -ItemType Directory -Force -Path $content
    foreach ($name in $assets + $gui + $particles) {
        # These exact assets are authoring outputs and can be regenerated.
        [IO.File]::Delete((Join-Path $content "$name.uasset"))
    }
    Invoke-Step (Join-Path $engine 'Build/BatchFiles/Build.bat') 'build' `
        @('FSDEditor','Win64','Development',"-Project=$uproject",'-WaitMutex','-NoHotReloadFromIDE')
    $authorLog = Join-Path $work 'author-editor.log'
    $authorArgs = $common + @('-run=PBMAuthor',"-abslog=$authorLog")
    if ($RuntimeOnly) { $authorArgs += '-RuntimeOnly' }
    Invoke-Step $editor 'author-console' $authorArgs
    if (!(Select-String -LiteralPath $authorLog -Quiet -SimpleMatch 'PBM_ASSETS_GENERATED')) { throw 'Asset authoring did not finish.' }
    Invoke-Step $editor 'cook-console' ($common + @('-run=Cook','-TargetPlatform=WindowsNoEditor',"-CookDir=$content",
        "-OutputDir=$cookedRoot",'-NoDefaultMaps','-NoGameAlwaysCook','-unversioned',"-abslog=$(Join-Path $work 'cook-editor.log')"))
}

# Extract only the two canonical packages needed for the visual patch.
$stockDir = Join-Path $work 'stock'
$stockContent = Join-Path $stockDir "FSD/Content/$stockFolder"
foreach ($filter in @("$stockProjectile.*",'Particles/P_ButcherRounds.*')) {
    Invoke-Step $unrealPak 'extract' @($StockPak,'-Extract',$stockDir,"-Filter=FSD/Content/$stockFolder/$filter",'-abslog=NUL')
}

Add-Type -Path $api
$version = [UAssetAPI.UnrealTypes.EngineVersion]::VER_UE4_27
$original = [UAssetAPI.UAsset]::new((Join-Path $stockContent 'Particles/P_ButcherRounds.uasset'), $version)
$assetJson = Join-Path $work 'P_ButcherRounds.json'
$original.SerializeJson() | Set-Content -LiteralPath $assetJson
$variantJson = Join-Path $work 'variants'
Invoke-Step 'node' 'particles-console' @((Join-Path $PSScriptRoot 'build-particles.cjs'),$assetJson,$variantJson)
$variantDir = Join-Path $work 'particles'
$null = New-Item -ItemType Directory -Force -Path $variantDir
foreach ($name in $particles) {
    $data = Get-Content -LiteralPath (Join-Path $variantJson "$name.json") -Raw
    [UAssetAPI.UAsset]::DeserializeJson($data).Write((Join-Path $variantDir "$name.uasset"))
}

$patched = Join-Path $work 'patched'
& (Join-Path $PSScriptRoot 'Patch-Projectile.ps1') -Source (Join-Path $stockContent "$stockProjectile.uasset") `
    -Library (Join-Path $cooked 'BPL_PBMPerformance.uasset') -Output (Join-Path $patched "$stockProjectile.uasset") -UAssetApiDll $api

$entries = [ordered]@{}
if (!$RuntimeOnly) {
    $registry = Join-Path $work 'AssetRegistry.bin'
    Invoke-Step $editor 'registry-console' ($common + @('-run=PBMAuthor',"-RegistryInput=$(Join-Path $cookedRoot 'FSD/AssetRegistry.bin')",
        "-RegistryOutput=$registry", "-abslog=$(Join-Path $work 'registry-editor.log')"))
    $entries['AssetRegistry.bin'] = $registry
    $assets += $gui
}
foreach ($ext in @('uasset','uexp')) {
    foreach ($name in $assets) { $entries["Content/$mount/$name.$ext"] = Join-Path $cooked "$name.$ext" }
    foreach ($name in $particles) { $entries["Content/$mount/$name.$ext"] = Join-Path $variantDir "$name.$ext" }
    $entries["Content/$stockFolder/$stockProjectile.$ext"] = Join-Path $patched "$stockProjectile.$ext"
}
foreach ($name in $assets) {
    # Mesh and material cooks can split additional data into a separate bulk file.
    $bulk = Join-Path $cooked "$name.ubulk"
    if (Test-Path -LiteralPath $bulk -PathType Leaf) { $entries["Content/$mount/$name.ubulk"] = $bulk }
}
$response = Join-Path $work 'pak-response.txt'
$entries.GetEnumerator() | ForEach-Object {
    if (!(Test-Path -LiteralPath $_.Value -PathType Leaf)) { throw "Missing asset $($_.Value)" }
    '"{0}" "../../../FSD/{1}"' -f $_.Value,$_.Key
} | Set-Content -LiteralPath $response -Encoding utf8NoBOM

$destination = if ($RuntimeOnly) { $work } else { Join-Path $project 'dist' }
$null = New-Item -ItemType Directory -Force -Path $destination
$output = Join-Path $destination "${mount}_P.pak"
Invoke-Step $unrealPak 'pack' @($output,"-Create=$response",'-compress','-abslog=NUL')
Invoke-Step $unrealPak 'verify' @($output,'-Verify','-abslog=NUL')
if (!(Select-String -LiteralPath (Join-Path $work 'verify.log') -Quiet -SimpleMatch "healthy, $($entries.Count) files checked")) {
    throw 'Pak verification did not confirm the assets.'
}
Get-FileHash -LiteralPath $output -Algorithm SHA256
