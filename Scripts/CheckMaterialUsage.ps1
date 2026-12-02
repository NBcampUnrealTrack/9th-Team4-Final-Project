<#
  패키징 전에 레벨 머티리얼의 Usage 플래그(Nanite, 인스턴스 메시 등)가 파일에 저장돼 있는지 점검한다.
  플래그가 빠진 머티리얼은 에디터에서는 멀쩡히 보이지만 패키징 빌드에서는 기본 머티리얼(회색 격자)로 바뀐다.

  사용:
    .\Scripts\CheckMaterialUsage.ps1            # 점검만
    .\Scripts\CheckMaterialUsage.ps1 -Fix       # 빠진 플래그를 켜고 저장
    .\Scripts\CheckMaterialUsage.ps1 -Maps "/Game/ProjectNF/Dev/Level/L_Lobby"
  에디터를 닫은 상태에서 실행한다. 에디터 모듈(Project_NFEditor)이 최신으로 빌드돼 있어야 한다.
  문제가 있으면 종료 코드 1.
#>
param(
    [switch]$Fix,
    [string[]]$Maps = @(
        "/Game/ProjectNF/Dev/Level/MainLevel/MainLevel",
        "/Game/ProjectNF/Dev/Level/LevelInstance/MainLevel/MainLevel_Instance"),
    [string]$EngineDir = "C:\5.7\UnrealEngine-5.7"
)

$ErrorActionPreference = "Stop"
$ProjectDir = Split-Path -Parent $PSScriptRoot
$Uproject = Join-Path $ProjectDir "Project_NF.uproject"
$Editor = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$Script = Join-Path $PSScriptRoot "CheckMaterialUsage.py"
$Out = Join-Path $ProjectDir "Saved\MaterialUsageReport.txt"
$Log = Join-Path $ProjectDir "Saved\MaterialUsageCommandlet.log"

# powershell -File 로 넘기면 여러 맵이 "a,b" 한 문자열로 들어오므로 쉼표로도 나눈다.
$Maps = @($Maps | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
$env:NF_MATUSAGE_MAPS = ($Maps -join ";")
$env:NF_MATUSAGE_OUT = $Out
$env:NF_MATUSAGE_FIX = if ($Fix) { "1" } else { "0" }
if (Test-Path $Out) { Remove-Item $Out -Force }

Write-Host "언리얼 헤드리스 실행 중... (수 분 걸릴 수 있음)"
& $Editor $Uproject -run=pythonscript "-script=$Script" -unattended -nop4 -nosplash -NullRHI -stdout -FullStdOutLogOutput *> $Log

if (-not (Test-Path $Out)) {
    Write-Host "결과 파일이 만들어지지 않았습니다. 로그: $Log" -ForegroundColor Red
    Select-String $Log -Pattern "Error|게임 모듈" | Select-Object -Last 15 | ForEach-Object { $_.Line }
    exit 2
}

Get-Content $Out -Encoding UTF8

# 에디터가 맵을 불러오면서 직접 남긴 "플래그를 새로 켜야 했다" 기록(가장 확실한 증거)
$auto = Select-String $Log -Pattern "Material (\S+) needed to have new flag set (\w+)" |
    ForEach-Object { "{0}  {1}" -f $_.Matches[0].Groups[1].Value.Split('.')[0], $_.Matches[0].Groups[2].Value } |
    Sort-Object -Unique
Write-Host ""
Write-Host "=== 에디터 자동 설정 로그 (파일에 없던 플래그) ==="
if ($auto) { $auto | ForEach-Object { Write-Host "  $_" } } else { Write-Host "  없음" }

if (Select-String $Out -Pattern "^맵: FAIL" -Encoding UTF8) {
    Write-Host "`n맵을 열지 못했습니다. 경로를 확인하세요." -ForegroundColor Red
    exit 2
}

$problems = (Select-String $Out -Pattern "^\[누락\]" -Encoding UTF8).Count
if ($problems -gt 0 -or $auto) {
    if (-not $Fix) { Write-Host "`n-Fix 를 붙여 다시 실행하면 플래그를 켜고 저장합니다." -ForegroundColor Yellow }
    exit 1
}
exit 0
