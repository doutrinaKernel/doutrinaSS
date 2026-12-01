# LeaksBypass — Instalador Windows (PC->Android)
# PowerShell 5+  |  Requer execucao como Administrador para ADB

$ErrorActionPreference = 'SilentlyContinue'
$Host.UI.RawUI.WindowTitle = "LEAKS BYPASS — Instalador"

# Habilita ANSI no terminal Windows 10+
$ESC = [char]27
$NG  = "$ESC[38;2;0;255;80m"
$NGD = "$ESC[38;2;0;200;60m"
$NGX = "$ESC[38;2;0;140;40m"
$DIM = "$ESC[2m"
$B   = "$ESC[1m"
$RD  = "$ESC[38;2;255;80;80m"
$YL  = "$ESC[38;2;200;255;100m"
$R   = "$ESC[0m"

Clear-Host

Write-Host ""
Write-Host "  $B$NG  ██╗     ███████╗ █████╗ ██╗  ██╗███████╗$R"
Write-Host "  $B$NGD  ██║     ██╔════╝██╔══██╗██║ ██╔╝██╔════╝$R"
Write-Host "  $B$NG  ██║     █████╗  ███████║█████╔╝ ███████╗$R"
Write-Host "  $B$NGD  ██║     ██╔══╝  ██╔══██║██╔═██╗ ╚════██║$R"
Write-Host "  $B$NG  ███████╗███████╗██║  ██║██║  ██╗███████║$R"
Write-Host "  $NGX  ╚══════╝╚══════╝╚═╝  ╚═╝╚═╝  ╚═╝╚══════╝$R"
Write-Host "  $B$NG  ██████╗ ██╗   ██╗██████╗  █████╗ ███████╗███████╗$R"
Write-Host "  $B$NGD  ██╔══██╗╚██╗ ██╔╝██╔══██╗██╔══██╗██╔════╝██╔════╝$R"
Write-Host "  $B$NG  ██████╔╝ ╚████╔╝ ██████╔╝███████║███████╗███████╗$R"
Write-Host "  $B$NGD  ██╔══██╗  ╚██╔╝  ██╔═══╝ ██╔══██║╚════██║╚════██║$R"
Write-Host "  $B$NG  ██████╔╝   ██║   ██║     ██║  ██║███████║███████║$R"
Write-Host "  $NGX  ╚═════╝    ╚═╝   ╚═╝     ╚═╝  ╚═╝╚══════╝╚══════╝$R"
Write-Host "  $NGX  ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━$R"
Write-Host "  ${DIM}  Passador de Replay Anti-Forense — PC → Android$R"
Write-Host "  $NGX  ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━$R"
Write-Host ""
Write-Host "  $B$NG◈  LEAKS — INSTALADOR$R"
Write-Host ""

# ── pasta de instalação ───────────────────────────────────────────────────────
$InstDir = "$env:APPDATA\LeaksBypass"
if (-not (Test-Path $InstDir)) { New-Item -ItemType Directory -Path $InstDir -Force | Out-Null }
Set-Location $InstDir

# ── verifica / baixa ADB ─────────────────────────────────────────────────────
Write-Host "  ${DIM}Verificando ADB...${R}" -NoNewline

$AdbPath = "$InstDir\platform-tools\adb.exe"
if (-not (Test-Path $AdbPath)) {
    Write-Host ""
    Write-Host "  $YL⚙  Baixando ADB platform-tools...${R}"

    $ZipUrl  = "https://dl.google.com/android/repository/platform-tools-latest-windows.zip"
    $ZipDest = "$InstDir\pt.zip"

    # barra de download
    $wc = New-Object System.Net.WebClient
    $dlDone = $false
    $job = [System.Threading.Tasks.Task]::Run({
        $wc.DownloadFile($ZipUrl, $ZipDest)
        $script:dlDone = $true
    })
    $frames = @('▰▱▱▱▱▱▱▱▱▱','▰▰▱▱▱▱▱▱▱▱','▰▰▰▱▱▱▱▱▱▱',
                '▰▰▰▰▱▱▱▱▱▱','▰▰▰▰▰▱▱▱▱▱','▰▰▰▰▰▰▱▱▱▱',
                '▰▰▰▰▰▰▰▱▱▱','▰▰▰▰▰▰▰▰▱▱','▰▰▰▰▰▰▰▰▰▱','▰▰▰▰▰▰▰▰▰▰')
    $i = 0
    while (-not $job.IsCompleted) {
        Write-Host -NoNewline "`r  $NG$($frames[$i % 10])${R}  ${DIM}baixando ADB...${R}"
        $i++; Start-Sleep -Milliseconds 180
    }
    Write-Host "`r  $NG▰▰▰▰▰▰▰▰▰▰${R}  ${DIM}baixando ADB...${R}"

    Expand-Archive -Path $ZipDest -DestinationPath $InstDir -Force
    Remove-Item $ZipDest -Force
    Write-Host "  $NG`✔  ADB instalado${R}"
} else {
    Write-Host "  $NG`✔${R}"
}

$env:PATH = "$InstDir\platform-tools;$env:PATH"

# ── baixa LeaksBypass.exe ─────────────────────────────────────────────────────
Write-Host "  ${DIM}Baixando LeaksBypass.exe...${R}"

$ExeUrl  = "https://raw.githubusercontent.com/doutrinaKernel/doutrinaSS/claude/win32-executable-rcp40t/LeaksBypass.exe"
$ExeDest = "$InstDir\LeaksBypass.exe"

$wc2 = New-Object System.Net.WebClient
$dlDone2 = $false
$job2 = [System.Threading.Tasks.Task]::Run({
    $wc2.DownloadFile($ExeUrl, $ExeDest)
})
$frames2 = @('▰▱▱▱▱▱▱▱▱▱','▰▰▱▱▱▱▱▱▱▱','▰▰▰▱▱▱▱▱▱▱',
             '▰▰▰▰▱▱▱▱▱▱','▰▰▰▰▰▱▱▱▱▱','▰▰▰▰▰▰▱▱▱▱',
             '▰▰▰▰▰▰▰▱▱▱','▰▰▰▰▰▰▰▰▱▱','▰▰▰▰▰▰▰▰▰▱','▰▰▰▰▰▰▰▰▰▰')
$j = 0
while (-not $job2.IsCompleted) {
    Write-Host -NoNewline "`r  $NG$($frames2[$j % 10])${R}  ${DIM}baixando...${R}"
    $j++; Start-Sleep -Milliseconds 180
}
Write-Host "`r  $NG▰▰▰▰▰▰▰▰▰▰${R}  ${DIM}baixando...${R}"

if (-not (Test-Path $ExeDest) -or (Get-Item $ExeDest).Length -lt 1024) {
    Write-Host "  $RD✘ Falha ao baixar LeaksBypass.exe${R}"
    pause; exit 1
}

Write-Host "  $NG`✔  LeaksBypass.exe obtido${R}"
Write-Host "  $NGX  ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━$R"
Write-Host ""
Write-Host "  ${DIM}Iniciando LeaksBypass...${R}"
Write-Host ""
Start-Sleep -Milliseconds 600

# ── lança o exe ──────────────────────────────────────────────────────────────
Start-Process -FilePath $ExeDest -WorkingDirectory $InstDir
