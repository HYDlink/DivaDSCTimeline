# 调用共享硬编码中文检查；只检查玩家可见源码。开发者诊断日志（log<< / log.Write 及其续行、diag=/error= 赋值）保持中文，予以放行。
$ErrorActionPreference='Stop'
$projectRoot=Split-Path $PSScriptRoot -Parent
& (Join-Path $projectRoot '../shared/tools/i18n/check-hardcoded-zh.ps1') -Root $projectRoot `
  -Files @('src/timeline_ui/timeline_view.cpp','src/timeline_ui/fonts.cpp','src/preview/preview_main.cpp','src/mod/mod.cpp') `
  -AllowedPattern 'log<<|^\s*<<|^\s*//|log\.Write\(|^\s*\+|diag=|error='
