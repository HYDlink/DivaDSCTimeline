# 打包 DivaDSCTimeline 本地 Release ZIP，默认输出到上级工作区的 releases/ 目录。
param(
  [string]$Version = '0.1.1',
  [string]$OutDir = ''
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
if (-not $OutDir) {
  $OutDir = Join-Path (Split-Path $projectRoot -Parent) 'releases'
}
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$source = Join-Path $projectRoot 'artifacts/release/DivaDSCTimeline'
$required = @('DivaDSCTimeline.dll', 'config.toml', 'settings.ini', 'LICENSE', 'THIRD_PARTY_NOTICES.md')
foreach ($f in $required) {
  if (-not (Test-Path -LiteralPath (Join-Path $source $f))) {
    throw "发行文件缺失：$f，请先运行 scripts/build.ps1"
  }
}

$stageRoot = Join-Path $projectRoot 'artifacts/release/.zip-stage'
if (Test-Path -LiteralPath $stageRoot) { Remove-Item -LiteralPath $stageRoot -Recurse -Force }
$modStage = Join-Path $stageRoot 'DivaDSCTimeline'
New-Item -ItemType Directory -Force -Path $modStage | Out-Null

try {
  foreach ($f in $required) {
    Copy-Item -LiteralPath (Join-Path $source $f) -Destination (Join-Path $modStage $f)
  }
  $readmePath = Join-Path $projectRoot 'README.md'
  if (Test-Path -LiteralPath $readmePath) {
    Copy-Item -LiteralPath $readmePath -Destination (Join-Path $modStage 'README.md')
  }

  $zipName = "DivaDSCTimeline-v$Version.zip"
  $zipPath = Join-Path $OutDir $zipName
  if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
  Compress-Archive -Path $modStage -DestinationPath $zipPath -CompressionLevel Optimal
  Write-Output "已生成 Release ZIP：$zipPath"
} finally {
  if (Test-Path -LiteralPath $stageRoot) { Remove-Item -LiteralPath $stageRoot -Recurse -Force }
}
