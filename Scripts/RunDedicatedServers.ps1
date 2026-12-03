<#
  같은 PC에서 데디 서버 여러 개(기본 7777, 7778)를 띄우고, 매치가 끝나 꺼지거나 크래시가 나면 다시 띄운다.
  서버는 한 판이 끝나면 스스로 종료하므로(한 프로세스 = 한 매치) 이 스크립트가 항상 켜져 있어야 한다.

  사용 (서버 패키지 폴더, Project_NFServer.exe 옆에 두고):
    powershell -ExecutionPolicy Bypass -File .\RunDedicatedServers.ps1
    powershell -ExecutionPolicy Bypass -File .\RunDedicatedServers.ps1 -Ports 7777,7778,7779
  종료: 이 창에서 Ctrl+C (실행 중인 서버는 그대로 남으니 작업 관리자에서 닫는다)

  포트포워딩/방화벽: UDP 게임 포트(7777, 7778...)와 Steam 조회 포트(27015, 27016...)를 연다.
  클라이언트 Config/DefaultGame.ini 의 [NF.Matchmaking] DedicatedServerAddresses 목록과 포트를 맞춘다.
#>
param(
    [int[]]$Ports = @(7777, 7778),
    [int]$QueryPortBase = 27015,
    [string]$ServerExe = "",
    [string]$ExtraArgs = "",
    [int]$RestartDelaySeconds = 2
)

$ErrorActionPreference = "Stop"
if (-not $ServerExe) { $ServerExe = Join-Path $PSScriptRoot "Project_NFServer.exe" }
if (-not (Test-Path $ServerExe)) {
    Write-Host "서버 실행 파일이 없습니다: $ServerExe" -ForegroundColor Red
    exit 1
}

# 포트마다 서버 프로세스 하나. 키 = 게임 포트, 값 = Process
$servers = @{}

function Start-NFServer([int]$Index, [int]$Port) {
    $queryPort = $QueryPortBase + $Index
    $argLine = "-port=$Port -QueryPort=$queryPort $ExtraArgs".Trim()
    $proc = Start-Process -FilePath $ServerExe -ArgumentList $argLine -PassThru
    Write-Host ("[{0:HH:mm:ss}] 서버 시작  port={1} queryport={2} pid={3}" -f (Get-Date), $Port, $queryPort, $proc.Id)
    return $proc
}

for ($i = 0; $i -lt $Ports.Count; $i++) {
    $servers[$Ports[$i]] = Start-NFServer $i $Ports[$i]
}

Write-Host "서버 $($Ports.Count)개 감시 중. Ctrl+C로 감시를 멈춥니다."
while ($true) {
    Start-Sleep -Seconds 1
    for ($i = 0; $i -lt $Ports.Count; $i++) {
        $port = $Ports[$i]
        $proc = $servers[$port]
        if ($proc.HasExited) {
            Write-Host ("[{0:HH:mm:ss}] 서버 종료  port={1} exit={2} -> {3}초 뒤 재시작" -f (Get-Date), $port, $proc.ExitCode, $RestartDelaySeconds)
            Start-Sleep -Seconds $RestartDelaySeconds
            $servers[$port] = Start-NFServer $i $port
        }
    }
}
