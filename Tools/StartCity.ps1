[CmdletBinding()]
param(
    [string] $EngineRoot,
    [switch] $Editor,
    [switch] $BuildOnly,
    [switch] $Check
)

$ErrorActionPreference = 'Stop'
$projectDir = Split-Path -Parent $PSScriptRoot
$projectFile = Join-Path $projectDir 'TMQCity.uproject'
$explicitRoot = $PSBoundParameters.ContainsKey('EngineRoot')

function Read-TMQJson([string] $Path) {
    Get-Content -Raw -Encoding UTF8 -LiteralPath $Path | ConvertFrom-Json
}

function Test-TMQProjectLink($Item, [string] $Target) {
    if (!$Item -or $Item.LinkType -ne 'Junction') { return $false }
    # Windows PowerShell 5.1 exposes Target as a string array, PowerShell 7
    # exposes a string. Only accept a junction to this exact directory.
    $paths = @($Item.Target)
    if ($paths.Count -ne 1 -or !$paths[0]) { return $false }
    $actual = [System.IO.Path]::GetFullPath($paths[0]).TrimEnd('\')
    return [string]::Equals($actual, $Target, [System.StringComparison]::OrdinalIgnoreCase)
}

function Get-TMQRunDirectory([string] $Source, [switch] $DryRun) {
    $target = [System.IO.Path]::GetFullPath($Source).TrimEnd('\')
    if ($target -notmatch '[^\x00-\x7F]') { return $target }
    # MSVC may misread non-ASCII paths in UnrealBuildTool response files.
    # Build and run through the same directory alias without moving any data.
    $base = Join-Path $env:LOCALAPPDATA 'TMQCity'
    if ($base -match '[^\x00-\x7F]') {
        throw 'Thư mục LocalAppData cũng có dấu. Hãy đặt dự án trong một đường dẫn không dấu để MSVC có thể biên dịch.'
    }
    $parent = Get-Item -LiteralPath $base -Force -ErrorAction SilentlyContinue
    if (!$parent -and !$DryRun) {
        [void][System.IO.Directory]::CreateDirectory($base)
        $parent = Get-Item -LiteralPath $base -Force
    }
    $taken = @{}
    if ($parent) {
        if (!$parent.PSIsContainer -or ($parent.Attributes -band [System.IO.FileAttributes]::ReparsePoint)) {
            throw "Cần một thư mục cục bộ thông thường tại $base. Trình chạy sẽ giữ nguyên mục đang có."
        }
        foreach ($item in Get-ChildItem -LiteralPath $base -Force -Filter 'Project*') {
            if ($item.Name -notmatch '^Project(-[0-9]+)?$') { continue }
            $taken[$item.Name] = $true
            if (Test-TMQProjectLink $item $target) { return $item.FullName }
        }
    }
    $name = 'Project'
    for ($i = 2; $taken.ContainsKey($name); $i++) { $name = "Project-$i" }
    $directory = Join-Path $base $name
    if ($DryRun) {
        Write-Host "Khi biên dịch, trình chạy sẽ tạo liên kết thư mục $directory"
        return $directory
    }
    # No -Force. Leave every existing entry untouched, including broken links.
    New-Item -ItemType Junction -Path $directory -Target $target -ErrorAction Stop | Out-Null
    $link = Get-Item -LiteralPath $directory -Force
    if (!(Test-TMQProjectLink $link $target)) { throw "Không xác minh được thư mục liên kết $directory" }
    return $directory
}

function Find-TMQEngines {
    # Epic records custom library locations here, including other drives.
    $manifest = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path -LiteralPath $manifest -PathType Leaf) {
        try {
            foreach ($entry in (Read-TMQJson $manifest).InstallationList) {
                if ($entry.AppName -match '^UE_5[.]') {
                    [pscustomobject]@{
                        Root = $entry.InstallLocation
                        Name = $entry.AppName
                        Label = $entry.AppVersion
                    }
                }
            }
        } catch {
            Write-Warning "Không đọc được danh sách cài đặt Epic. Đang kiểm tra các vị trí khác."
        }
    }

    foreach ($registry in @('HKLM:\SOFTWARE\EpicGames\Unreal Engine',
                            'HKLM:\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine')) {
        foreach ($key in Get-ChildItem -LiteralPath $registry -ErrorAction SilentlyContinue) {
            $path = (Get-ItemProperty -LiteralPath $key.PSPath -ErrorAction SilentlyContinue).InstalledDirectory
            if ($path) { [pscustomobject]@{ Root = $path; Name = $key.PSChildName; Label = '' } }
        }
    }
    $builds = Get-Item -LiteralPath 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    if ($builds) {
        foreach ($key in $builds.GetValueNames()) {
            [pscustomobject]@{ Root = $builds.GetValue($key); Name = $key; Label = '' }
        }
    }

    foreach ($base in @($env:ProgramW6432, $env:ProgramFiles) | Select-Object -Unique) {
        if (!$base) { continue }
        $epic = Join-Path $base 'Epic Games'
        foreach ($dir in Get-ChildItem -LiteralPath $epic -Directory -Filter 'UE_5.*' -ErrorAction SilentlyContinue) {
            [pscustomobject]@{ Root = $dir.FullName; Name = $dir.Name; Label = '' }
        }
    }
}

function Get-TMQEngine($Entry, [string] $Association) {
    if ([string]::IsNullOrWhiteSpace($Entry.Root)) { throw 'Thiếu đường dẫn thư mục Unreal Engine.' }
    $root = (Get-Item -LiteralPath $Entry.Root -ErrorAction SilentlyContinue).FullName
    if (!$root) { throw "Không tìm thấy thư mục Unreal Engine tại $($Entry.Root)" }
    $build = Join-Path $root 'Engine\Build\BatchFiles\Build.bat'
    $exe = Join-Path $root 'Engine\Binaries\Win64\UnrealEditor.exe'
    $metadata = Join-Path $root 'Engine\Build\Build.version'
    foreach ($path in @($build, $exe, $metadata)) {
        if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Bản cài Unreal Engine còn thiếu $path" }
    }
    $info = Read-TMQJson $metadata
    $major = [int]$info.MajorVersion
    $minor = [int]$info.MinorVersion
    $patch = [int]$info.PatchVersion
    if ($major -ne 5 -or $minor -lt 6) { throw "TMQ City cần Unreal Engine 5.6 trở lên trong dòng 5.x. Đã thấy $major.$minor." }
    $version = [version]"$major.$minor.$patch"
    $names = @($Entry.Name, $Entry.Label, (Split-Path -Leaf $root), $info.BranchName) -join ' '
    $preview = ($names -match 'preview|pre[-_ ]?release|early[-_ ]?access|beta|alpha|UE5[+-]Main\b')
    $match = $Association -and ($Association -eq "$major.$minor" -or
                                $Association -eq "$version" -or $Association -eq $Entry.Name)
    [pscustomobject]@{
        Root = $root; Build = $build; Exe = $exe; Version = $version
        Match = [bool]$match; Preview = [bool]$preview
    }
}

try {
    if ($Editor -and $BuildOnly) { throw 'Chỉ chọn một trong hai tùy chọn -Editor và -BuildOnly.' }
    if (!(Test-Path -LiteralPath $projectFile -PathType Leaf)) { throw "Không tìm thấy dự án $projectFile" }
    $association = [string](Read-TMQJson $projectFile).EngineAssociation
    Write-Host "TMQ City | $projectFile"
    if ($explicitRoot) {
        $entry = [pscustomobject]@{ Root = $EngineRoot; Name = ''; Label = '' }
        $engine = Get-TMQEngine $entry $association
    } else {
        $known = @{}
        foreach ($entry in Find-TMQEngines) {
            try {
                $candidate = Get-TMQEngine $entry $association
                # Keep Epic's preview flags even when a second registry entry
                # or directory points to the very same installation.
                if ($known.ContainsKey($candidate.Root)) {
                    $prior = $known[$candidate.Root]
                    $candidate.Preview = $candidate.Preview -or $prior.Preview
                    $candidate.Match = $candidate.Match -or $prior.Match
                }
                $known[$candidate.Root] = $candidate
            } catch {
                if ($Check) { Write-Host "Bỏ qua bản cài chưa phù hợp. $($_.Exception.Message)" }
            }
        }
        $engine = $known.Values | Sort-Object -Property @(
            @{ Expression = 'Preview'; Descending = $false }
            @{ Expression = 'Match'; Descending = $true }
            @{ Expression = 'Version'; Descending = $true }
            @{ Expression = 'Root'; Descending = $false }
        ) | Select-Object -First 1
        if (!$engine) {
            throw "Chưa tìm thấy Unreal Engine 5.6 trở lên. Hãy cài xong UE $association trong Epic Games Launcher hoặc chỉ định thư mục bằng -EngineRoot."
        }
    }

    Write-Host "Unreal Engine $($engine.Version) | $($engine.Root)"
    if ($engine.Preview) { Write-Warning 'Đây là bản Unreal Engine thử nghiệm.' }
    if (!$engine.Match) { Write-Host "Dự án khai báo UE $association. Trình chạy sẽ giữ nguyên tệp .uproject." }
    $runDir = Get-TMQRunDirectory -Source $projectDir -DryRun:$Check
    $runFile = Join-Path $runDir 'TMQCity.uproject'
    Write-Host "Đường dẫn dùng cho Unreal | $runFile"
    $buildArgs = @('TMQCityEditor', 'Win64', 'Development', "-Project=$runFile", '-WaitMutex', '-NoHotReloadFromIDE', '-MaxParallelActions=5')
    # Start-Process joins its arguments into a single command line. Retain the
    # quotes around the absolute project path, including spaces and accents.
    $launchArgs = '"' + $runFile + '"'
    if (!$Editor) { $launchArgs += ' -game -windowed -ResX=1600 -ResY=900' }
    if ($Check) {
        Write-Host 'Chỉ kiểm tra đường dẫn và lệnh. Không biên dịch hay mở game.'
        Write-Host ('"{0}" TMQCityEditor Win64 Development -Project="{1}" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=5' -f $engine.Build,$runFile)
        if (!$BuildOnly) { Write-Host ('"{0}" {1}' -f $engine.Exe,$launchArgs) }
        exit 0
    }
} catch {
    Write-Host "Không thể chuẩn bị TMQ City. $($_.Exception.Message)" -ForegroundColor Red
    exit 2
}

try {
    Write-Host 'Đang biên dịch TMQ City. Lần đầu có thể mất vài phút.'
    Push-Location -LiteralPath $runDir
    try {
        & $engine.Build @buildArgs
        $result = $LASTEXITCODE
    } finally {
        Pop-Location
    }
    if ($result -ne 0) {
        Write-Host "Biên dịch thất bại (mã $result). Xem thông báo phía trên và kiểm tra bộ công cụ C++ cho Unreal Engine." -ForegroundColor Red
        exit $result
    }
    if ($BuildOnly) { Write-Host 'Đã biên dịch xong TMQ City.'; exit 0 }
    if ($Editor) { Write-Host 'Đang mở Unreal Editor.' } else { Write-Host 'Đang mở TMQ City.' }
    Start-Process -FilePath $engine.Exe -WorkingDirectory $runDir -ArgumentList $launchArgs -ErrorAction Stop
    exit 0
} catch {
    Write-Host "Không thể chạy TMQ City. $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}
