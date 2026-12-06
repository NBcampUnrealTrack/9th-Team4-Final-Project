<#
  같은 PC에서 모드별 데디 서버를 띄우고, 매치가 끝나 꺼지거나 크래시가 나면 같은 모드로 다시 띄운다.
  서버는 한 판이 끝나면 스스로 종료하므로(한 프로세스 = 한 매치) 이 스크립트가 항상 켜져 있어야 한다.

  모드마다 자기 레벨을 연다(8인 MainLevel, 2v2 2v2Level, 1v1 1v1Level).
  GameMode는 각 레벨 World Settings에도 지정돼 있지만, 실행 인자의 ?game= 으로 한 번 더 고정한다(?game= 이 우선).
  서버는 다른 모드의 그룹을 거절하고(NF_SERVER_BUSY),
  그 그룹은 같은 모드의 다음 서버로 넘어간다. 같은 모드에 서버가 두 개면 하나가 재시작하는 동안 다른 하나가 받는다.

  사용 (서버 패키지 폴더, Project_NFServer.exe 옆에 두고):
    powershell -ExecutionPolicy Bypass -File .\RunDedicatedServers.ps1
    powershell -ExecutionPolicy Bypass -File .\RunDedicatedServers.ps1 -Only standard_8
  종료: 이 창에서 Ctrl+C (이 창이 띄운 서버도 함께 종료된다)
  시작할 때 같은 포트로 남아 있던 서버를 먼저 끄고, 서버가 정해진 포트를 실제로 잡았는지 확인한다.
  (창을 X로 닫으면 서버가 남을 수 있지만, 다음 실행 때 정리된다)

  포트포워딩/방화벽: 필요 없다. 게임 접속은 Steam 릴레이(SteamSockets)를 거치고, 서버는 Steam에 나가는 연결만 한다.
  클라이언트는 Steam 서버 목록에서 서버 SteamID를 찾아 steam.<SteamID>:<-port> 로 접속한다(-port 는 가상 포트로만 쓰인다).
  (DefaultEngine.ini 의 GameNetDriver를 IpNetDriver로 되돌린 빌드라면 예전처럼 UDP 게임 포트 7777~와 조회 포트 27015~를 연다.)
#>
param(
    # 이 큐들만 띄운다(예: -Only standard_8,duo_4). 비우면 전부.
    [string[]]$Only = @(),
    [int]$QueryPortBase = 27015,
    [string]$ServerExe = "",
    # 8인(standard_8) 서버가 여는 레벨. 2v2/1v1은 아래 $Servers의 Map을 쓴다.
    [string]$Map = "/Game/ProjectNF/Dev/Level/MainLevel/MainLevel",
    [string]$ExtraArgs = "",
    [int]$RestartDelaySeconds = 2,
    # Steam 데디 서버 API가 쓸 AppID. 서버 패키지에는 steam_appid.txt가 없어(클라만 실행 시 자동 생성)
    # 이 값을 넘기지 않으면 AppId 0으로 초기화에 실패한다. 0이면 넘기지 않는다.
    [int]$SteamAppId = 480
)

# 서버 PC 사양에 맞게 줄이거나 늘린다. 같은 큐에 포트를 두 개 두면 재시작 중에도 그 모드를 받을 수 있다.
$GameModeRoot = "/Game/ProjectNF/Dev/Core"
$LevelRoot = "/Game/ProjectNF/Dev/Level/MainLevel"
$Servers = @(
    @{ Queue = "standard_8"; Port = 7777; Map = $Map;                  Game = "$GameModeRoot/BP_NF_GameMode.BP_NF_GameMode_C" },
    @{ Queue = "standard_8"; Port = 7778; Map = $Map;                  Game = "$GameModeRoot/BP_NF_GameMode.BP_NF_GameMode_C" },
    @{ Queue = "duo_4";      Port = 7779; Map = "$LevelRoot/2v2Level"; Game = "$GameModeRoot/BP_NF_GameMode2v2.BP_NF_GameMode2v2_C" },
    @{ Queue = "duel_2";     Port = 7780; Map = "$LevelRoot/1v1Level"; Game = "$GameModeRoot/BP_NF_GameMode1v1.BP_NF_GameMode1v1_C" },
    # 2v2·1v1 두 번째 서버. 기존 서버의 포트·조회 포트(27015~27018)가 바뀌지 않게 목록 끝에 붙인다(조회 포트 27019, 27020).
    @{ Queue = "duo_4";      Port = 7781; Map = "$LevelRoot/2v2Level"; Game = "$GameModeRoot/BP_NF_GameMode2v2.BP_NF_GameMode2v2_C" },
    @{ Queue = "duel_2";     Port = 7782; Map = "$LevelRoot/1v1Level"; Game = "$GameModeRoot/BP_NF_GameMode1v1.BP_NF_GameMode1v1_C" }
)

$ErrorActionPreference = "Stop"
if (-not $ServerExe) { $ServerExe = Join-Path $PSScriptRoot "Project_NFServer.exe" }
if (-not (Test-Path $ServerExe)) {
    Write-Host "서버 실행 파일이 없습니다: $ServerExe" -ForegroundColor Red
    exit 1
}
# 조회 포트는 전체 목록 순번으로 고정한다(-Only로 걸러도 27015~27018 매핑이 바뀌지 않게).
for ($i = 0; $i -lt $Servers.Count; $i++) { $Servers[$i].QueryPort = $QueryPortBase + $i }
if ($Only.Count -gt 0) { $Servers = @($Servers | Where-Object { $Only -contains $_.Queue }) }
if ($Servers.Count -eq 0) {
    Write-Host "띄울 서버가 없습니다. -Only 값을 확인하세요." -ForegroundColor Red
    exit 1
}

# 외부 서버 명부 쓰기 키: 이 스크립트 옆 ServerDirectorySecret.txt 첫 줄. 서버가 NF_DIRECTORY_SECRET 환경 변수로 받는다.
$secretFile = Join-Path $PSScriptRoot "ServerDirectorySecret.txt"
if (Test-Path $secretFile) {
    $secret = (Get-Content $secretFile -TotalCount 1 -ErrorAction SilentlyContinue)
    if ($secret) { $env:NF_DIRECTORY_SECRET = $secret.Trim(); Write-Host "서버 명부 쓰기 키를 읽었습니다 (ServerDirectorySecret.txt)." }
} else {
    Write-Host "ServerDirectorySecret.txt 가 없습니다. 서버 명부를 쓰는 빌드라면 키 파일을 이 폴더에 두세요." -ForegroundColor Yellow
}

# 자식 프로세스(서버)가 환경 변수를 물려받아 SteamGameServer_Init이 이 AppID로 초기화된다.
if ($SteamAppId -gt 0) {
    $env:SteamAppId = "$SteamAppId"
    $env:SteamGameId = "$SteamAppId"
}

# 서버마다 프로세스 하나. 인덱스로 조회 포트를 나눈다.
$procs = @{}
$startedAt = @{}
$portChecked = @{}
$ServerProcessName = [System.IO.Path]::GetFileNameWithoutExtension($ServerExe)
# Shipping 패키지는 자식 프로세스 이름이 Project_NFServer-Win64-Shipping 이므로 이 이름으로 시작하는 프로세스를 모두 우리 서버로 본다.

# 패키지 루트의 Project_NFServer.exe는 Binaries\Win64\Project_NFServer.exe를 자식으로 띄우는 런처다.
# 포트는 자식이 잡으므로, 확인/종료는 런처와 자식(프로세스 트리)을 함께 다룬다.
function Get-NFProcessTreeIds([int]$RootId) {
    $ids = @($RootId)
    $children = @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$RootId" -ErrorAction SilentlyContinue)
    foreach ($child in $children) { $ids += Get-NFProcessTreeIds ([int]$child.ProcessId) }
    return $ids
}

function Stop-NFServerTree([int]$RootId) {
    & taskkill.exe /PID $RootId /T /F 2>$null | Out-Null
}

# 이 UDP 포트를 잡고 있는 프로세스 id 목록
function Get-UdpPortOwners([int]$Port) {
    @(Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue |
        Select-Object -ExpandProperty OwningProcess -Unique)
}

# 포트를 비운다. 데디 서버가 잡고 있으면 종료, 다른 프로그램이면 $false.
function Clear-NFPort([int]$Port) {
    foreach ($ownerId in (Get-UdpPortOwners $Port)) {
        $owner = Get-Process -Id $ownerId -ErrorAction SilentlyContinue
        if (-not $owner) { continue }
        if (-not ($owner.ProcessName -like "$ServerProcessName*")) {
            Write-Host ("[{0:HH:mm:ss}] 포트 {1}을 다른 프로그램이 쓰는 중: {2} (pid {3})" -f (Get-Date), $Port, $owner.ProcessName, $ownerId) -ForegroundColor Red
            return $false
        }
        Write-Host ("[{0:HH:mm:ss}] 포트 {1}에 남아 있던 서버 종료 (pid {2})" -f (Get-Date), $Port, $ownerId) -ForegroundColor Yellow
        Stop-Process -Id $ownerId -Force -ErrorAction SilentlyContinue
        $owner.WaitForExit(5000) | Out-Null
    }
    return ((Get-UdpPortOwners $Port).Count -eq 0)
}

# 시작 전에 정리: 이 스크립트가 쓸 게임 포트를 잡고 있거나, 같은 -port= 로 떠 있는 남은 서버를 끈다.
# 정리하지 않으면 새 서버가 포트를 못 잡고 7781, 7782... 로 밀려나고,
# 클라이언트는 예전 서버에 붙어 맵만 로드된 채 조작이 안 된다.
$ourPorts = @($Servers | ForEach-Object { $_.Port })
$stale = @(Get-CimInstance Win32_Process -Filter "Name LIKE '$ServerProcessName%.exe'" -ErrorAction SilentlyContinue |
    Where-Object { $_.CommandLine -match '-port=(\d+)' -and $ourPorts -contains [int]$Matches[1] })
foreach ($p in $stale) {
    Write-Host ("[{0:HH:mm:ss}] 남아 있던 서버 종료  pid={1}  {2}" -f (Get-Date), $p.ProcessId, $p.CommandLine) -ForegroundColor Yellow
    Stop-Process -Id $p.ProcessId -Force -ErrorAction SilentlyContinue
}
if ($stale.Count -gt 0) { Start-Sleep -Seconds 2 }
foreach ($port in $ourPorts) {
    if (-not (Clear-NFPort $port)) {
        Write-Host "포트 $port 을(를) 비울 수 없어 중단합니다. 해당 프로그램을 닫고 다시 실행하세요." -ForegroundColor Red
        exit 1
    }
}

function Start-NFServer([int]$Index) {
    $server = $Servers[$Index]
    if (-not (Clear-NFPort $server.Port)) {
        Write-Host ("[{0:HH:mm:ss}] 포트 {1}이 사용 중이라 서버를 띄우지 않습니다. {2}초 뒤 다시 시도" -f (Get-Date), $server.Port, $RestartDelaySeconds) -ForegroundColor Red
        return $null
    }
    $queryPort = $server.QueryPort
    $mapUrl = $server.Map
    if ($server.Game) { $mapUrl += "?game=$($server.Game)" }
    $argLine = "$mapUrl -port=$($server.Port) -QueryPort=$queryPort $ExtraArgs".Trim()
    $proc = Start-Process -FilePath $ServerExe -ArgumentList $argLine -PassThru
    $startedAt[$Index] = Get-Date
    $portChecked[$Index] = $false
    Write-Host ("[{0:HH:mm:ss}] 서버 시작  queue={1} port={2} queryport={3} map={4} pid={5}" -f (Get-Date), $server.Queue, $server.Port, $queryPort, $server.Map, $proc.Id)
    return $proc
}

# 서버가 정해진 포트를 실제로 잡았는지 확인한다. 다른 포트로 밀려났으면 클라이언트가 못 찾으므로 끄고 다시 띄운다.
function Test-NFServerPort([int]$Index) {
    $proc = $procs[$Index]
    if (-not $proc -or $proc.HasExited -or $portChecked[$Index]) { return }
    $elapsed = ((Get-Date) - $startedAt[$Index]).TotalSeconds
    $server = $Servers[$Index]
    $treeIds = Get-NFProcessTreeIds $proc.Id
    # Steam 릴레이(SteamSockets)로 받으면 게임 포트 대신 Steam 조회 포트만 잡으므로 둘 중 하나면 정상이다.
    $owners = @(Get-UdpPortOwners $server.Port) + @(Get-UdpPortOwners $server.QueryPort)
    if (@($owners | Where-Object { $treeIds -contains $_ }).Count -gt 0) {
        $portChecked[$Index] = $true
        Write-Host ("[{0:HH:mm:ss}] 포트 확인  queue={1} port={2} pid={3} OK" -f (Get-Date), $server.Queue, $server.Port, $proc.Id) -ForegroundColor Green
        return
    }
    if ($elapsed -lt 60) { return }
    $bound = @($treeIds | ForEach-Object { Get-NetUDPEndpoint -OwningProcess $_ -ErrorAction SilentlyContinue } | Select-Object -ExpandProperty LocalPort -Unique)
    Write-Host ("[{0:HH:mm:ss}] 서버가 포트 {1}을 잡지 못함 (실제: {2}) queue={3} pid={4} -> 종료 후 재시작" -f (Get-Date), $server.Port, ($bound -join ","), $server.Queue, $proc.Id) -ForegroundColor Red
    Stop-NFServerTree $proc.Id
    $portChecked[$Index] = $true
}

try {
    for ($i = 0; $i -lt $Servers.Count; $i++) {
        $procs[$i] = Start-NFServer $i
    }

    Write-Host "서버 $($Servers.Count)개 감시 중. Ctrl+C로 멈추면 이 창이 띄운 서버도 함께 종료됩니다."
    while ($true) {
        Start-Sleep -Seconds 1
        for ($i = 0; $i -lt $Servers.Count; $i++) {
            $proc = $procs[$i]
            if (-not $proc -or $proc.HasExited) {
                $server = $Servers[$i]
                $exitCode = if ($proc) { $proc.ExitCode } else { "-" }
                Write-Host ("[{0:HH:mm:ss}] 서버 종료  queue={1} port={2} exit={3} -> {4}초 뒤 재시작" -f (Get-Date), $server.Queue, $server.Port, $exitCode, $RestartDelaySeconds)
                Start-Sleep -Seconds $RestartDelaySeconds
                $procs[$i] = Start-NFServer $i
                continue
            }
            Test-NFServerPort $i
        }
    }
}
finally {
    # Ctrl+C 또는 창 종료 시 이 스크립트가 띄운 서버를 정리해 다음 실행 때 포트가 남지 않게 한다.
    foreach ($proc in $procs.Values) {
        if ($proc -and -not $proc.HasExited) {
            Write-Host ("서버 종료 pid={0}" -f $proc.Id) -ForegroundColor Yellow
            Stop-NFServerTree $proc.Id
        }
    }
}
