[CmdletBinding()]
param(
    [string]$HellForgePath = 'E:\Hellforge\HellForge',
    [string]$ZigPath,
    [string]$SevenZipPath = (Join-Path $env:ProgramFiles '7-Zip\7z.exe'),
    [switch]$VerifyOnly
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$id = 'local.democratic-mind-control'
$version = '0.3.0'
$baselineVersion = '0.2.2'
$baselineSha256 = '8947620809433ed8dbac21f0f2ddd173eb053fd1f7668c249c8c37ca30eec5ab'
$dllName = 'democratic_mind_control.dll'
$native = 'src/democratic_mind_control.c'
$addon = 'src/democratic_mind_control.lua'
$patch = '9ba626afa44a3aa3.patch_0'
$patches = @($patch, "$patch.gpu_resources", "$patch.stream")
$sources = @(
    'hellforge-mod.json', 'README.md', $native, 'src/vanilla_ai.h', 'src/despawn.h', $addon,
    'tests/regression.c', 'tests/despawn_regression.h', 'tests/lua_runner.c', 'tests/visuals.lua'
)
$members = $sources + $dllName + @($patches | ForEach-Object { "data/$_" })

$sdk = Join-Path $HellForgePath 'app\sdk'
$cli = Join-Path $HellForgePath 'app\cli\HellForge.Cli.exe'
$zig = if ($ZigPath) { $ZigPath } else { Join-Path $HellForgePath 'tools\zig\zig.exe' }
$lua = Join-Path $HellForgePath 'game\bin\lua51.dll'
$bingus = Join-Path $HellForgePath 'mods\Bingus Shared Loader'
$python = Get-Command python -CommandType Application | Select-Object -First 1 -ExpandProperty Source
$packager = Join-Path $PSScriptRoot 'tools\package_mod.py'
foreach ($file in @($zig, $cli, $lua, $SevenZipPath, $packager, (Join-Path $sdk 'hellforge_mod.h'),
                    (Join-Path $bingus 'manifest.json'), (Join-Path $bingus 'BingusSharedLoader-manifest.json'))) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file" }
}
$sdk = (Resolve-Path -LiteralPath $sdk).ProviderPath
$cli = (Resolve-Path -LiteralPath $cli).ProviderPath
$zig = (Resolve-Path -LiteralPath $zig).ProviderPath
$lua = (Resolve-Path -LiteralPath $lua).ProviderPath
$bingus = (Resolve-Path -LiteralPath $bingus).ProviderPath
$SevenZipPath = (Resolve-Path -LiteralPath $SevenZipPath).ProviderPath

function Get-Sha256([string]$Path) {
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Test-Manifest([string]$Root) {
    $path = Join-Path $Root 'hellforge-mod.json'
    $manifest = Get-Content -LiteralPath $path -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($manifest.format -ne 1 -or $manifest.id -cne $id -or $manifest.version -cne $version -or
        [string]::IsNullOrWhiteSpace($manifest.name) -or [string]::IsNullOrWhiteSpace($manifest.description) -or
        $manifest.coop -cne 'shared' -or $manifest.gameplay -isnot [bool] -or !$manifest.gameplay -or
        $manifest.code.entry -cne $dllName -or $manifest.code.dll -cne $dllName -or
        $manifest.code.sdk -ne 20 -or $manifest.code.game -isnot [string] -or $manifest.code.game -cne '25480438' -or
        $manifest.code.prebuilt -isnot [bool] -or !$manifest.code.prebuilt) {
        throw "Invalid HellForge manifest in $path"
    }
}

function Invoke-Zig([string[]]$Options) {
    & $zig cc -std=c11 -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror -I $sdk @Options
    if ($LASTEXITCODE -ne 0) { throw "Zig C11 exited with code $LASTEXITCODE" }
}

function Invoke-Packager([string[]]$Options) {
    & $python -B $packager @Options
    if ($LASTEXITCODE -ne 0) { throw "Archive tooling exited with code $LASTEXITCODE" }
}

function Invoke-Regression([string]$Root, [string]$TestDir, [string]$LuaAddon) {
    $null = [IO.Directory]::CreateDirectory($TestDir)
    $dll = Join-Path $Root $dllName
    $nativeTest = Join-Path $TestDir 'regression.exe'
    $luaTest = Join-Path $TestDir 'lua_runner.exe'
    Push-Location -LiteralPath $TestDir
    try {
        Invoke-Zig @('-UNDEBUG', '-municode', (Join-Path $Root 'tests\regression.c'), '-o', $nativeTest)
        & $nativeTest $dll (Join-Path $Root 'hellforge-mod.json')
        if ($LASTEXITCODE -ne 0) { throw "Offline C regression exited with code $LASTEXITCODE" }
        Invoke-Zig @('-municode', (Join-Path $Root 'tests\lua_runner.c'), '-o', $luaTest)
        & $luaTest $lua $LuaAddon (Join-Path $Root 'tests\visuals.lua') $dll
        if ($LASTEXITCODE -ne 0) { throw "Game LuaJIT regression exited with code $LASTEXITCODE" }
    } finally {
        Pop-Location
    }
}

function Test-IsolatedStage([string]$Package, [string]$Root, [string]$Dll, [string]$ContentHash,
                            [string]$PreviousPackage) {
    $install = Join-Path $Root 'install'
    $plan = Join-Path $Root 'loader-plan.txt'
    $session = Join-Path $Root 'session-mods.json'
    $null = [IO.Directory]::CreateDirectory($Root)
    $null = & $cli create-install --root $install
    if ($LASTEXITCODE -ne 0) { throw "Isolated create-install exited with code $LASTEXITCODE" }
    $mods = [IO.Directory]::CreateDirectory((Join-Path $install 'mods')).FullName
    $null = & $cli mod-add --install $install --file $PreviousPackage
    if ($LASTEXITCODE -ne 0) { throw "Isolated baseline mod-add exited with code $LASTEXITCODE" }
    $baseline = @(Get-ChildItem -LiteralPath $mods -File -Filter '*.zip')
    if ($baseline.Count -ne 1 -or (Get-Sha256 $baseline[0].FullName) -cne (Get-Sha256 $PreviousPackage)) {
        throw 'Isolated baseline archive differs from the original ZIP'
    }
    $null = & $cli mod-add --install $install --file $Package
    if ($LASTEXITCODE -ne 0) { throw "Isolated candidate mod-add exited with code $LASTEXITCODE" }
    $imported = @(Get-ChildItem -LiteralPath $mods -File -Filter '*.zip')
    if ($imported.Count -ne 1 -or (Get-Sha256 $imported[0].FullName) -cne (Get-Sha256 $Package)) {
        throw 'Isolated import did not leave exactly one copy of the candidate ZIP'
    }
    Write-Host "PASS isolated v$baselineVersion to v$version import leaves one ZIP"
    # Co-stage the installed dependency from a disposable copy. Its archive
    # and ours share an archive name and must survive as distinct patch sets.
    $bingusStage = [IO.Directory]::CreateDirectory((Join-Path $mods 'Bingus Shared Loader')).FullName
    $loaderInfo = Get-Content -LiteralPath (Join-Path $bingus 'BingusSharedLoader-manifest.json') -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($loaderInfo.steam_build -ne 25480438 -or $loaderInfo.display_version -cnotmatch '^v(\d+)(?:\.\d+)*$' -or
        [int]$Matches[1] -lt 20 -or $loaderInfo.provides.addon_discovery -ne 1) {
        throw 'Expected Bingus Shared Loader v20+ for build 25480438'
    }
    $loaderManifest = Get-Content -LiteralPath (Join-Path $bingus 'manifest.json') -Raw -Encoding UTF8 | ConvertFrom-Json
    $loaderId = 'pack.' + ([Guid]$loaderManifest.Guid).ToString('D')
    $loaderMembers = @('BingusSharedLoader-README.txt', 'thumbnail.png') + @($patches | ForEach-Object { "data/$_" })
    foreach ($file in $loaderMembers) {
        $source = Join-Path $bingus $file
        $pin = $loaderInfo.files.PSObject.Properties[$file]
        if (!$pin -or (Get-Sha256 $source) -ine $pin.Value) { throw "Bingus Shared Loader hash mismatch for $file" }
        $destination = Join-Path $bingusStage $file
        $null = [IO.Directory]::CreateDirectory((Split-Path -Parent $destination))
        Copy-Item -LiteralPath $source -Destination $destination
    }
    foreach ($file in @('manifest.json', 'BingusSharedLoader-manifest.json')) {
        Copy-Item -LiteralPath (Join-Path $bingus $file) -Destination (Join-Path $bingusStage $file)
    }
    $stageJson = & $cli mods-stage --install $install --plan $plan --logs (Join-Path $Root 'logs') --session-mods $session
    if ($LASTEXITCODE -ne 0) { throw "Isolated mods-stage exited with code $LASTEXITCODE" }
    $result = $stageJson | Out-String | ConvertFrom-Json
    $mod = @($result.mods | Where-Object id -CEQ $id)
    $loaderMod = @($result.mods | Where-Object id -CEQ $loaderId)
    $sessionMods = @((Get-Content -LiteralPath $session -Raw -Encoding UTF8 | ConvertFrom-Json).mods | Where-Object id -CEQ $id)
    $addonStaged = @($patches | ForEach-Object { $_.Replace('.patch_0', '.patch_1') })
    if ($result.codeMods -ne 1 -or !$result.loaderRequired -or @($result.mods).Count -ne 2 -or
        $mod.Count -ne 1 -or $loaderMod.Count -ne 1 -or
        $mod[0].id -cne $id -or $mod[0].version -cne $version -or $mod[0].code -cne $dllName -or
        $mod[0].dataFiles -ne $patches.Count -or $sessionMods.Count -ne 1 -or $sessionMods[0].hash -cne $ContentHash -or
        @(Compare-Object ($patches + $addonStaged) @($result.staged) -CaseSensitive).Count -ne 0) {
        throw 'Isolated mods-stage content differs from ZIP'
    }
    $entry = @(Select-String -LiteralPath $plan -SimpleMatch -Pattern "mod`t$id`t")
    if ($entry.Count -ne 1) { throw 'Isolated loader plan is missing the code mod' }
    $fields = $entry[0].Line -split "`t"
    if ($fields.Length -ne 4 -or $fields[2] -cne $sessionMods[0].folder -or
        (Get-Sha256 $fields[3]) -cne (Get-Sha256 $Dll)) {
        throw 'Isolated loader plan DLL differs from ZIP'
    }
    for ($index = 0; $index -lt $patches.Count; ++$index) {
        $loaderFile = $patches[$index]
        $loaderCopy = Join-Path $install "game\data\$loaderFile"
        $loaderSource = Join-Path $bingusStage "data\$loaderFile"
        $addonCopy = Join-Path $install ('game\data\' + $addonStaged[$index])
        $addonSource = Join-Path (Split-Path -Parent $Dll) "data\$loaderFile"
        if ((Get-Sha256 $loaderCopy) -cne (Get-Sha256 $loaderSource) -or
            (Get-Sha256 $addonCopy) -cne (Get-Sha256 $addonSource)) {
            throw "Isolated staging changed $loaderFile in one of the patch sets"
        }
    }
    foreach ($problem in $result.problems) {
        if ($problem -notmatch '^Forge Credits art: not shown this session .*bundles\.nxa is missing') {
            throw "Unexpected isolated staging problem: $problem"
        }
    }
    Write-Host 'PASS isolated mods-stage with Bingus, both patch sets, loader DLL and content hash'
}

$output = [IO.Directory]::CreateDirectory((Join-Path $PSScriptRoot 'build')).FullName
if ((Get-Item -LiteralPath $output -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
    throw "Expected a regular build directory at $output"
}
$zipName = "DemocraticMindControl-$version-HellForge.zip"
$zip = Join-Path $output $zipName
$previousPackage = Join-Path $output "DemocraticMindControl-$baselineVersion-HellForge.zip"
if (!(Test-Path -LiteralPath $previousPackage -PathType Leaf) -or
    (Get-Sha256 $previousPackage) -cne $baselineSha256) {
    throw "Missing or changed v$baselineVersion ZIP baseline at $previousPackage"
}
$work = Join-Path $output ('.stage-' + [Guid]::NewGuid().ToString('N'))
$candidate = Join-Path $work $zipName
$savedEnvironment = @{}
$environment = [ordered]@{
    TEMP = 'temp'
    TMP = 'temp'
    LOCALAPPDATA = 'local-appdata'
    APPDATA = 'appdata'
    ZIG_GLOBAL_CACHE_DIR = 'zig-global'
    ZIG_LOCAL_CACHE_DIR = 'zig-local'
    DOTNET_CLI_HOME = 'dotnet'
    DOTNET_BUNDLE_EXTRACT_BASE_DIR = 'dotnet-bundle'
}

try {
    $null = [IO.Directory]::CreateDirectory($work)
    foreach ($key in $environment.Keys) {
        $savedEnvironment[$key] = [Environment]::GetEnvironmentVariable($key, 'Process')
        $directory = [IO.Directory]::CreateDirectory((Join-Path $work $environment[$key])).FullName
        [Environment]::SetEnvironmentVariable($key, $directory, 'Process')
    }
    Push-Location -LiteralPath $work
    try {
        if ($VerifyOnly) {
            Copy-Item -LiteralPath $zip -Destination $candidate
        } else {
            $stage = [IO.Directory]::CreateDirectory((Join-Path $work 'package')).FullName
            foreach ($name in $sources) {
                $destination = Join-Path $stage $name
                $null = [IO.Directory]::CreateDirectory((Split-Path -Parent $destination))
                Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination $destination
            }
            Test-Manifest $stage
            Invoke-Packager @('patch', $stage)
            Invoke-Zig @('-shared', '-s', (Join-Path $stage $native), '-o', (Join-Path $stage $dllName))
            Write-Host 'Offline C and game LuaJIT regression before ZIP'
            Invoke-Regression $stage (Join-Path $work 'before-zip') (Join-Path $stage $addon)
            Invoke-Packager (@('pack', $stage, $candidate) + $members)
        }

        $archive = $candidate
        & $SevenZipPath t $archive
        if ($LASTEXITCODE -ne 0) { throw "7z t exited with code $LASTEXITCODE" }
        $extracted = Join-Path $work 'extracted'
        Invoke-Packager (@('reopen', $extracted, $archive) + $members)
        Invoke-Packager @('compare-visuals', $extracted, $previousPackage)
        Test-Manifest $extracted
        if (!$VerifyOnly) {
            foreach ($name in $members) {
                if ((Get-Sha256 (Join-Path $stage $name)) -cne (Get-Sha256 (Join-Path $extracted $name))) {
                    throw "ZIP content differs from the build for $name"
                }
            }
        }
        $dll = Join-Path $extracted $dllName
        Invoke-Zig @('-c', (Join-Path $extracted $native), '-o', (Join-Path $work 'reopened.obj'))
        Write-Host 'Offline C and game LuaJIT regression from ZIP'
        Invoke-Regression $extracted (Join-Path $work 'after-zip') (Join-Path $extracted 'recovered-addon.lua')

        $hashJson = & $cli mod-hash --mod $archive
        if ($LASTEXITCODE -ne 0) { throw "HellForge mod-hash exited with code $LASTEXITCODE" }
        $modHash = $hashJson | Out-String | ConvertFrom-Json
        if ($modHash.id -cne $id -or $modHash.version -cne $version -or
            $modHash.class -cne 'code' -or $modHash.hash -cnotmatch '^[a-f0-9]{64}$') {
            throw 'HellForge mod-hash returned unexpected metadata'
        }
        Test-IsolatedStage $archive (Join-Path $work 'isolated-stage') $dll $modHash.hash $previousPackage
        $zipSha = Get-Sha256 $archive
        if (!$VerifyOnly) {
            if (Test-Path -LiteralPath $zip -PathType Leaf) {
                [IO.File]::Replace($candidate, $zip, (Join-Path $work 'previous.zip'))
            } else {
                [IO.File]::Move($candidate, $zip)
            }
        }
        if ((Get-Sha256 $zip) -cne $zipSha) { throw 'Final ZIP differs from the verified ZIP' }
        [pscustomobject]@{
            Zip = $zip
            ZipSha256 = $zipSha
            DllSha256 = Get-Sha256 $dll
            HellForgeModHash = $modHash.hash
        } | Format-List
    } finally {
        Pop-Location
    }
} finally {
    foreach ($key in $savedEnvironment.Keys) {
        [Environment]::SetEnvironmentVariable($key, $savedEnvironment[$key], 'Process')
    }
    if (Test-Path -LiteralPath $work -PathType Container) {
        $resolved = (Resolve-Path -LiteralPath $work).ProviderPath
        if ((Split-Path -Parent $resolved) -cne (Resolve-Path -LiteralPath $output).ProviderPath -or
            (Split-Path -Leaf $resolved) -cnotmatch '^\.stage-[a-f0-9]{32}$' -or
            ((Get-Item -LiteralPath $resolved -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Refusing to clean unexpected staging path $resolved"
        }
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
