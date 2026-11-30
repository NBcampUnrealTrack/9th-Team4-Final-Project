<#
.SYNOPSIS
    패키징(쿠킹) 후, 쿠커가 맵에서 참조를 따라가지 못해 빠졌을 수 있는 에셋을 점검한다.

.DESCRIPTION
    쿠커는 MapsToCook의 맵에서 "직접 참조"만 따라간다. 아래 세 종류는 따라가지 못하므로
    쿠킹 결과(Saved/Cooked/<Platform>)에 실제로 들어갔는지 확인한다.
      1) C++ 코드(Source/**/*.h, *.cpp)에 "/Game/..." 문자열로 적힌 에셋
      2) Config/Default*.ini 에 "/Game/..." 로 적힌 에셋
      3) GameplayCue 에셋 (태그로만 실행되므로 참조가 없다)

    빠진 항목이 있으면 Config/DefaultGame.ini 의 DirectoriesToAlwaysCook(폴더 단위) 또는
    Config/DefaultEditor.ini 의 [AlwaysCookMaps] +Map=(파일 단위)에 추가하고 다시 패키징한다.
    일부러 패키지에 넣지 않는 경로(에디터 도구·테스트 전용 등)는 Scripts/CookCoverageIgnore.txt 에 적는다.

.PARAMETER Platform
    쿠킹 플랫폼 폴더 이름. 클라이언트: Windows (기본값), 데디 서버: WindowsServer

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File Scripts\CheckCookCoverage.ps1
    powershell -ExecutionPolicy Bypass -File Scripts\CheckCookCoverage.ps1 -Platform WindowsServer
#>
param(
    [string]$Platform = "Windows",
    [string]$ProjectDir = (Split-Path -Parent $PSScriptRoot)
)

$ErrorActionPreference = "Stop"
$ProjectName = "Project_NF"
$ContentDir  = Join-Path $ProjectDir "Content"
$CookedDir   = Join-Path $ProjectDir "Saved\Cooked\$Platform\$ProjectName\Content"
$IgnoreFile  = Join-Path $PSScriptRoot "CookCoverageIgnore.txt"

if (-not (Test-Path $CookedDir)) {
    Write-Host "[오류] 쿠킹 결과 폴더가 없습니다: $CookedDir" -ForegroundColor Red
    Write-Host "       먼저 $Platform 플랫폼으로 패키징(쿠킹)하세요."
    exit 2
}

# 무시 목록: 한 줄에 패키지 경로 하나(/Game/...), '#' 뒤는 주석
# 공통 목록(CookCoverageIgnore.txt) + 플랫폼 전용 목록(CookCoverageIgnore.<Platform>.txt)을 함께 읽는다.
$Ignore = @{}
$IgnoreFiles = @($IgnoreFile, (Join-Path $PSScriptRoot "CookCoverageIgnore.$Platform.txt"))
foreach ($file in $IgnoreFiles) {
    if (-not (Test-Path $file)) { continue }
    foreach ($line in Get-Content $file -Encoding UTF8) {
        $p = ($line -split '#')[0].Trim()
        if ($p) { $Ignore[$p.ToLowerInvariant()] = $true }
    }
}

# "/Game/A/B.B_C" -> "/Game/A/B"
function Get-PackageName([string]$Path) {
    $p = $Path.Trim().Trim('"', "'")
    $last = $p.LastIndexOf('/')
    $dot = $p.IndexOf('.', [Math]::Max($last, 0))
    if ($dot -gt 0) { $p = $p.Substring(0, $dot) }
    return $p.TrimEnd('/')
}

function Test-PackageFile([string]$Root, [string]$PackageName) {
    $rel = $PackageName.Substring("/Game/".Length).Replace('/', '\')
    return (Test-Path -LiteralPath (Join-Path $Root "$rel.uasset")) -or
           (Test-Path -LiteralPath (Join-Path $Root "$rel.umap"))
}

$results = New-Object System.Collections.Generic.List[object]
function Add-Check([string]$Kind, [string]$PackageName, [string]$Where) {
    if ($PackageName -notlike "/Game/*") { return }
    $key = $PackageName.ToLowerInvariant()
    if ($script:Seen.ContainsKey("$Kind|$key")) { return }
    $script:Seen["$Kind|$key"] = $true

    if ($Ignore.ContainsKey($key))                          { $state = "IGNORED" }
    elseif (Test-PackageFile $CookedDir $PackageName)      { $state = "OK" }
    elseif (-not (Test-PackageFile $ContentDir $PackageName)) { $state = "NO_SOURCE" }
    else                                                   { $state = "MISSING" }
    $results.Add([pscustomobject]@{ Kind = $Kind; State = $state; Package = $PackageName; Where = $Where })
}
$script:Seen = @{}

# 1) C++ 코드의 "/Game/..." 문자열
$pattern = '"(/Game/[^"]+)"'
Get-ChildItem (Join-Path $ProjectDir "Source") -Recurse -Include *.h, *.cpp | ForEach-Object {
    $file = $_
    $rel = $file.FullName.Substring($ProjectDir.Length + 1)
    Select-String -LiteralPath $file.FullName -Pattern $pattern -AllMatches | ForEach-Object {
        foreach ($m in $_.Matches) {
            Add-Check "Code" (Get-PackageName $m.Groups[1].Value) "${rel}:$($_.LineNumber)"
        }
    }
}

# 2) ini 의 "/Game/..." 값
#    폴더 경로(DirectoriesToAlwaysCook, 에셋 매니저 스캔 경로 등)와 에디터 전용 설정은 패키지 대상이 아니므로 제외한다.
$iniSkipFiles = @("DefaultEditorPerProjectUserSettings.ini")
$iniSkipKeys  = '^\s*[;+\-!]?\s*(DirectoriesToAlwaysCook|DirectoriesToNeverCook|PrimaryAssetTypesToScan|SimpleMapName|EditorStartupMap)\b'
foreach ($ini in Get-ChildItem (Join-Path $ProjectDir "Config") -Filter "Default*.ini") {
    if ($iniSkipFiles -contains $ini.Name) { continue }
    Select-String -LiteralPath $ini.FullName -Pattern '(/Game/[A-Za-z0-9_/\.\-]+)' -AllMatches | ForEach-Object {
        if ($_.Line.TrimStart().StartsWith(';')) { return }
        if ($_.Line -match $iniSkipKeys) { return }
        foreach ($m in $_.Matches) {
            $pkg = Get-PackageName $m.Groups[1].Value
            $dir = Join-Path $ContentDir ($pkg.Substring("/Game/".Length).Replace('/', '\'))
            if (Test-Path -LiteralPath $dir -PathType Container) { continue }
            Add-Check "Config" $pkg "Config\$($ini.Name):$($_.LineNumber)"
        }
    }
}

# 3) GameplayCue 에셋 (큰 파일은 GC 블루프린트가 아니므로 건너뛴다)
$gcMarkers = @("GameplayCueNotify_Static", "GameplayCueNotify_Actor", "GameplayCueNotify_Burst",
               "GameplayCueNotify_Looping", "GameplayCueNotify_BurstLatent", "/Script/Project_NF.NFGC_")
$latin1 = [System.Text.Encoding]::GetEncoding(28591)
Get-ChildItem (Join-Path $ContentDir "ProjectNF") -Recurse -Filter *.uasset |
    Where-Object { $_.Length -lt 2MB -and $_.FullName -notmatch '\\__External' } |
    ForEach-Object {
        $text = $latin1.GetString([System.IO.File]::ReadAllBytes($_.FullName))
        foreach ($marker in $gcMarkers) {
            if ($text.Contains($marker)) {
                $pkg = "/Game/" + $_.FullName.Substring($ContentDir.Length + 1).Replace('\', '/') -replace '\.uasset$', ''
                Add-Check "GameplayCue" $pkg "-"
                break
            }
        }
    }

# 출력
$missing  = @($results | Where-Object State -eq "MISSING")
$noSource = @($results | Where-Object State -eq "NO_SOURCE")
$ok       = @($results | Where-Object State -eq "OK").Count
$ignored  = @($results | Where-Object State -eq "IGNORED").Count

Write-Host ""
Write-Host "=== 쿠킹 누락 점검 ($Platform) ===" -ForegroundColor Cyan
Write-Host "쿠킹 결과: $CookedDir"
Write-Host ("확인 {0}개 / 정상 {1} / 누락 {2} / 원본 없음 {3} / 무시 {4}" -f $results.Count, $ok, $missing.Count, $noSource.Count, $ignored)

if ($missing.Count -gt 0) {
    Write-Host ""
    Write-Host "[누락] 원본은 있는데 쿠킹되지 않았습니다. 다시 패키징하기 전에 쿠킹 범위에 추가하세요." -ForegroundColor Red
    foreach ($group in ($missing | Group-Object Kind)) {
        Write-Host "  - $($group.Name) ($($group.Count))" -ForegroundColor Yellow
        foreach ($r in ($group.Group | Sort-Object Package)) {
            if ($r.Where -ne "-") { Write-Host "      $($r.Package)    <- $($r.Where)" }
            else                  { Write-Host "      $($r.Package)" }
        }
    }
    Write-Host ""
    Write-Host "  추가 방법:"
    Write-Host "    폴더 단위 : Config\DefaultGame.ini   [/Script/UnrealEd.ProjectPackagingSettings]"
    Write-Host "                +DirectoriesToAlwaysCook=(Path=""/Game/폴더"")"
    Write-Host "    파일 단위 : Config\DefaultEditor.ini [AlwaysCookMaps]"
    Write-Host "                +Map=/Game/폴더/에셋이름"
    Write-Host "    일부러 빼는 경로(에디터·테스트 전용)는 Scripts\CookCoverageIgnore.txt 에 추가"
}

if ($noSource.Count -gt 0) {
    Write-Host ""
    Write-Host "[원본 없음] 참조하는 에셋 파일이 프로젝트에 없습니다 (이름 변경·삭제 확인 필요)." -ForegroundColor DarkYellow
    foreach ($r in ($noSource | Sort-Object Package)) { Write-Host "      $($r.Package)    <- $($r.Where)" }
}

if ($missing.Count -eq 0) {
    Write-Host ""
    Write-Host "누락 없음." -ForegroundColor Green
    exit 0
}
exit 1
