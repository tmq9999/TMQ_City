# Run from any folder with Windows PowerShell 5.1 or PowerShell 7.
# No Unreal installation, editor process or graphics device is required.
[CmdletBinding()]
param()

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$sdk = '10.0.26100.0'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere -PathType Leaf)) {
    throw 'Visual Studio Installer and vswhere.exe are required.'
}

$install = & $vswhere -latest -products '*' -version '[17.0,18.0)' `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if ($LASTEXITCODE -ne 0 -or -not $install) {
    throw 'Visual Studio 2022 with the MSVC x64 C++ build tools was not found.'
}
Import-Module (Join-Path $install 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
Enter-VsDevShell -VsInstallPath $install -SkipAutomaticLocation `
    -DevCmdArguments "-arch=x64 -host_arch=x64 -winsdk=$sdk -no_logo"
if ($env:VSCMD_ARG_TGT_ARCH -ne 'x64' -or $env:VSCMD_ARG_HOST_ARCH -ne 'x64' -or
    "$env:WindowsSDKVersion".TrimEnd('\') -ne $sdk) {
    throw "Expected a native x64 developer shell with Windows SDK $sdk."
}

$output = Join-Path (Split-Path -Parent $PSScriptRoot) 'Intermediate\Tests'
New-Item -Path $output -ItemType Directory -Force | Out-Null
$model = @('CitySim.obj','Chronicle.obj','Accords.obj')
$suites = [ordered]@{
    OperationsTests   = @('Operations.obj') + $model
    CitySimTests      = $model
    ChronicleTests    = $model
    ValleyTreatyTests = $model + @('Geometry.obj', 'Architecture.obj', 'Transport.obj', 'Valley.obj')
    CampaignTests     = $model + @('Geometry.obj', 'Architecture.obj', 'Transport.obj', 'Valley.obj')
    ArchitectureTests = @('Geometry.obj', 'Architecture.obj')
    FlagsTests        = @('Geometry.obj', 'Flags.obj')
    RiverTests        = @('Flotilla.obj', 'Geometry.obj', 'Architecture.obj', 'Transport.obj', 'Valley.obj')
    TransportTests    = @('Geometry.obj', 'Transport.obj')
    StreetLifeTests   = @('FootTraffic.obj', 'Geometry.obj', 'Transport.obj', 'Valley.obj', 'Architecture.obj')
    WaterfrontTests   = @('Geometry.obj', 'Skyline.obj', 'Landmarks.obj', 'DinnerCruise.obj', 'Promenade.obj')
}

Push-Location -LiteralPath $output
try {
    # Relative paths keep compiler and linker arguments independent of the project's
    # parent directory. Compile shared objects once, then link each test's own main.
    $sources = @(
        '..\..\Source\TMQCity\Model\Operations.cpp'
        '..\..\Source\TMQCity\Model\CitySim.cpp'
        '..\..\Source\TMQCity\Model\Chronicle.cpp'
        '..\..\Source\TMQCity\Model\Accords.cpp'
        '..\..\Source\TMQCity\Geometry\Geometry.cpp'
        '..\..\Source\TMQCity\Geometry\Architecture.cpp'
        '..\..\Source\TMQCity\Geometry\Flags.cpp'
        '..\..\Source\TMQCity\Geometry\Transport.cpp'
        '..\..\Source\TMQCity\Geometry\FootTraffic.cpp'
        '..\..\Source\TMQCity\Geometry\Flotilla.cpp'
        '..\..\Source\TMQCity\Geometry\Valley.cpp'
        '..\..\Source\TMQCity\Geometry\Skyline.cpp'
        '..\..\Source\TMQCity\Geometry\Landmarks.cpp'
        '..\..\Source\TMQCity\Geometry\DinnerCruise.cpp'
        '..\..\Source\TMQCity\Geometry\Promenade.cpp'
    )
    foreach ($name in $suites.Keys) { $sources += "..\..\Tests\$name.cpp" }
    Write-Host "MSVC $env:VCToolsVersion x64, Windows SDK $sdk"
    & cl.exe /nologo /std:c++20 /permissive- /utf-8 /validate-charset /Zc:__cplusplus `
        /DNOMINMAX /DWIN32_LEAN_AND_MEAN /EHsc /GR- /W4 /WX /O2 /MD /MP /c @sources
    if ($LASTEXITCODE -ne 0) { throw "Compilation failed (exit $LASTEXITCODE)." }

    foreach ($name in $suites.Keys) {
        $objects = $suites[$name]
        Write-Host "Running $name"
        & link.exe /nologo /machine:x64 /incremental:no /wx "/out:$name.exe" "$name.obj" @objects
        if ($LASTEXITCODE -ne 0) { throw "Link failed for $name (exit $LASTEXITCODE)." }
        & ".\$name.exe"
        if ($LASTEXITCODE -ne 0) { throw "$name failed (exit $LASTEXITCODE)." }
    }
    Write-Host "All $($suites.Count) native test suites passed."
}
finally {
    Pop-Location
}


