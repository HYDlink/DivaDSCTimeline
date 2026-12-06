cmake_minimum_required(VERSION 3.24)
project(DivaDSCTimeline LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_options(/utf-8 /W4 /permissive-)
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

# 由 locales/*.toml 生成文本 ID 和内嵌语言数据；键或占位符不一致时构建失败。
add_executable(I18nGen tools/i18n_gen.cpp)
target_include_directories(I18nGen PRIVATE third_party/vendor/toml)
file(GLOB I18N_LOCALES CONFIGURE_DEPENDS locales/*.toml)
set(I18N_OUT ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_custom_command(OUTPUT ${I18N_OUT}/i18n_keys.h ${I18N_OUT}/i18n_data.inc
  COMMAND I18nGen ${CMAKE_CURRENT_SOURCE_DIR}/locales ${I18N_OUT}
  DEPENDS I18nGen ${I18N_LOCALES})
add_custom_target(i18n_generated DEPENDS ${I18N_OUT}/i18n_keys.h ${I18N_OUT}/i18n_data.inc)

# dsc_core：纯 C++，不依赖游戏与 ImGui。
add_library(dsc_core STATIC src/dsc_core/dsc_format.cpp src/dsc_core/dsc_timeline.cpp src/dsc_core/viewport.cpp)
target_include_directories(dsc_core PUBLIC src)

# timeline_ui：游戏内与离线预览共用的 ImGui 组件。
add_library(timeline_ui STATIC src/timeline_ui/timeline_view.cpp src/timeline_ui/fonts.cpp src/i18n.cpp src/ui_theme.cpp
  third_party/vendor/imgui/imgui.cpp third_party/vendor/imgui/imgui_draw.cpp
  third_party/vendor/imgui/imgui_tables.cpp third_party/vendor/imgui/imgui_widgets.cpp
  third_party/vendor/imgui/backends/imgui_impl_win32.cpp third_party/vendor/imgui/backends/imgui_impl_dx11.cpp)
add_dependencies(timeline_ui i18n_generated)
target_include_directories(timeline_ui PUBLIC src ${I18N_OUT} third_party/vendor/imgui third_party/vendor/imgui/backends PRIVATE third_party/vendor/toml)
target_link_libraries(timeline_ui PUBLIC dsc_core d3d11 dxgi d3dcompiler dwmapi imm32)

# 游戏内插件：DML 加载的 DLL。只读游戏内存，不安装函数 Hook。
add_library(DivaDSCTimeline SHARED src/mod/mod.cpp src/mod/settings.cpp src/game_bridge/pv_bridge.cpp
  src/game_bridge/seek_bridge.cpp src/ui_color_output.cpp src/ui_color_profile.cpp)
target_link_libraries(DivaDSCTimeline PRIVATE timeline_ui)

add_executable(DivaDSCTimelinePreview WIN32 src/preview/preview_main.cpp)
target_link_libraries(DivaDSCTimelinePreview PRIVATE timeline_ui windowscodecs ole32 shell32)

enable_testing()
add_executable(DscCoreTests tests/dsc_core_tests.cpp)
target_link_libraries(DscCoreTests PRIVATE dsc_core)
add_test(NAME dsc_core合成数据验收 COMMAND DscCoreTests)
# 已解包游戏资产存在时追加全量解析（只读）；路径来自 shared/docs/EXTRACTED_ASSETS_INDEX.md。
set(DSC_CORPUS_DIR "F:/DivaKaraOkeLyrics/main-extract/rom/script" CACHE PATH "全量解析用的 .dsc 目录")
if(EXISTS "${DSC_CORPUS_DIR}")
  add_test(NAME dsc_core全量解析验收 COMMAND DscCoreTests "${DSC_CORPUS_DIR}")
endif()
add_executable(ModSettingsTests tests/mod_settings_tests.cpp src/mod/settings.cpp)
target_link_libraries(ModSettingsTests PRIVATE timeline_ui)
add_test(NAME 插件设置解析验收 COMMAND ModSettingsTests "${CMAKE_CURRENT_SOURCE_DIR}/settings.ini")
# 非游戏宿主加载：确认导出齐全，且因构建身份不符自动停用、不读原生地址、不崩溃。
add_executable(DllCheck tests/dll_check.cpp)
add_test(NAME 插件非游戏宿主加载验收 COMMAND DllCheck "$<TARGET_FILE:DivaDSCTimeline>")
add_test(NAME 文案硬编码检查 COMMAND pwsh -NoProfile -File "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check-i18n.ps1")
