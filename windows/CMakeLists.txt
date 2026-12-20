cmake_minimum_required(VERSION 3.18)
project(AuroraDesktop VERSION 1.2.2.1 LANGUAGES CXX RC)
if(NOT WIN32)
  message(FATAL_ERROR "Use a Windows x64 toolchain")
endif()
add_executable(Aurora WIN32 src/main.cpp src/app.rc)
set_property(SOURCE src/app.rc APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/aurora.ico" "${CMAKE_CURRENT_SOURCE_DIR}/src/app.manifest")
target_compile_features(Aurora PRIVATE cxx_std_17)
target_compile_definitions(Aurora PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00 WINVER=0x0A00)
if(MINGW)
  target_link_options(Aurora PRIVATE -municode -static -s)
  target_compile_options(Aurora PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wno-missing-field-initializers;-Wno-cast-function-type>)
elseif(MSVC)
  target_compile_options(Aurora PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/utf-8;/W4>)
  target_link_options(Aurora PRIVATE /MANIFEST:NO)
endif()
target_link_libraries(Aurora PRIVATE d2d1 dwrite windowscodecs dwmapi imm32 shell32 ole32 oleaut32 oleacc uuid winhttp shlwapi gdi32 comdlg32 comctl32 advapi32 wtsapi32 iphlpapi)
enable_testing()
set(NET "$ENV{SystemRoot}/Microsoft.NET/Framework64/v4.0.30319")
set(META "$ENV{SystemRoot}\\System32\\WinMetadata")
configure_file(src/Helper.cs Helper.cs COPYONLY)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/AuroraHelper.exe"
    COMMAND "${NET}/csc.exe" /nologo /codepage:65001 /target:winexe /platform:x64 /optimize+
    /out:AuroraHelper.exe /r:System.Drawing.dll /r:System.Web.Extensions.dll
    /utf8output /r:System.Runtime.dll
    "/r:${META}/Windows.Foundation.winmd" "/r:${META}/Windows.Storage.winmd" "/r:${META}/Windows.System.winmd"
    Helper.cs
    DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/Helper.cs" VERBATIM)
add_custom_target(AuroraWorker ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/AuroraHelper.exe")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/AuroraHelper.exe" DESTINATION .)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../build/media" DESTINATION . OPTIONAL)
add_test(NAME selftest COMMAND Aurora --selftest)
install(TARGETS Aurora RUNTIME DESTINATION .)
install(FILES README.md Restore.cmd ../LICENSE DESTINATION .)
