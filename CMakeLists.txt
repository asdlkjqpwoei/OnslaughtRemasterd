cmake_minimum_required(VERSION 4.2)
set(CMAKE_CONFIGURATION_TYPES "Debug;Release" CACHE STRING "Supported build configurations" FORCE)
project(Onslaught2 LANGUAGES CXX RC)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug>:Embedded>")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/bin")
add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/utf-8;/bigobj;/permissive-;/MP3>")
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)

add_library(InterfaceRenderer STATIC third_party/imgui/imgui.cpp third_party/imgui/imgui_draw.cpp
	third_party/imgui/imgui_tables.cpp third_party/imgui/imgui_widgets.cpp third_party/imgui/backends/imgui_impl_dx12.cpp)
target_include_directories(InterfaceRenderer PUBLIC third_party/imgui third_party/DirectX-Headers/include/directx)
target_link_libraries(InterfaceRenderer PRIVATE d3dcompiler)
# Release workers use independent draw lists. ImGui's allocation inspector
# writes to the global UI context even for detached lists. Keep it in Debug.
target_compile_definitions(InterfaceRenderer PUBLIC "$<$<CONFIG:Release>:IMGUI_DISABLE_DEBUG_TOOLS>")
file(GLOB GameFiles CONFIGURE_DEPENDS Game/*.cpp Game/*.h)
add_library(GameCore STATIC ${GameFiles})
target_include_directories(GameCore PUBLIC Game third_party)
file(GLOB ClientFiles CONFIGURE_DEPENDS app/*.cpp app/*.h render/*.cpp render/*.h)
file(GLOB SoundClips CONFIGURE_DEPENDS assets/*.wav)
set_property(SOURCE assets/Media.rc APPEND PROPERTY OBJECT_DEPENDS "${SoundClips}")
add_executable(Onslaught2 WIN32 ${ClientFiles} app/app.manifest assets/Media.rc)
# Compile the landscape and particles once per configuration with the selected Windows SDK.
cmake_host_system_information(RESULT WindowsKitsRoot QUERY WINDOWS_REGISTRY
	"HKLM/SOFTWARE/Microsoft/Windows Kits/Installed Roots" VALUE "KitsRoot10")
find_program(ShaderCompiler NAMES fxc.exe
	HINTS "${WindowsKitsRoot}/bin/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}/x64" NO_CACHE REQUIRED)
set(ShaderDir "${CMAKE_CURRENT_BINARY_DIR}/shaders/$<CONFIG>")
function(CompileGameShader File Entry Profile Symbol)
	set(Source "${CMAKE_CURRENT_SOURCE_DIR}/render/${File}.hlsl")
	set(Header "${ShaderDir}/${Symbol}.h")
	add_custom_command(OUTPUT "${Header}"
		COMMAND "${CMAKE_COMMAND}" -E make_directory "${ShaderDir}"
		COMMAND "${ShaderCompiler}" /nologo /WX /Ges /O3 /T "${Profile}" /E "${Entry}" /Vn "${Symbol}"
			/Fh "${Header}" "${Source}"
		DEPENDS "${Source}" VERBATIM)
	target_sources(Onslaught2 PRIVATE "${Header}")
endfunction()

set(GameShaders render/Terrain.hlsl render/ParticleShader.hlsl)
set_source_files_properties(${GameShaders} PROPERTIES HEADER_FILE_ONLY TRUE VS_TOOL_OVERRIDE None)
target_sources(Onslaught2 PRIVATE ${GameShaders})
CompileGameShader(Terrain Terrain cs_5_0 TerrainBytecode)
CompileGameShader(ParticleShader Emit cs_5_0 EmitBytecode)
CompileGameShader(ParticleShader Expand vs_5_0 ExpandBytecode)
CompileGameShader(ParticleShader Shade ps_5_0 ShadeBytecode)
target_include_directories(Onslaught2 PRIVATE "${ShaderDir}")
target_include_directories(Onslaught2 PRIVATE render assets third_party/DirectX-Headers/include)
target_link_libraries(Onslaught2 PRIVATE GameCore InterfaceRenderer windowsapp user32 ole32 windowscodecs d3d12 dxgi dxguid xaudio2 shell32 comdlg32 comctl32)
set_target_properties(Onslaught2 PROPERTIES
	VS_GLOBAL_RootNamespace Onslaught2 VS_GLOBAL_AppxPackage false
	VS_GLOBAL_WindowsPackageType None VS_GLOBAL_OutputType WinExe
	VS_GLOBAL_PrependPriInitialPath false VS_GLOBAL_ProjectPriIndexName Application
	VS_GLOBAL_ProjectPriFileName resources.pri VS_GLOBAL_AppContainerApplication false
	VS_GLOBAL_WindowsAppSDKSelfContained true VS_GLOBAL_WindowsAppSdkAutoInitialize false
	VS_GLOBAL_UseWinUI true VS_GLOBAL_CppWinRTOptimized true VS_GLOBAL_CppWinRTRootNamespaceAutoMerge true
	VS_GLOBAL_GeneratedFilesDir "$(ProjectDir)g\\$(Configuration)\\"
	VS_GLOBAL_WindowsTargetPlatformMinVersion "10.0.19041.0"
	VS_GLOBAL_EnableNativePackageReferenceSupport true VS_GLOBAL_RestoreRecursive false
	VS_USER_PROPS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/WinUI.props"
	VS_PACKAGE_REFERENCES "Microsoft.Windows.CppWinRT_2.0.250303.1;Microsoft.WindowsAppSDK.WinUI_1.8.260224000;Microsoft.Web.WebView2_1.0.3179.45;Microsoft.Windows.SDK.BuildTools_10.0.26100.4654")
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT Onslaught2)

enable_testing()
foreach(Suite Combat Session Profile Integration Chinese Clock Random Lighting)
	add_executable(${Suite}Tests tests/${Suite}Tests.cpp)
	target_link_libraries(${Suite}Tests PRIVATE GameCore)
	set_target_properties(${Suite}Tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
	if(Suite STREQUAL "Clock")
		add_test(NAME Clock COMMAND ClockTests Blue2350 Blue6089 Red2350 Red3197 Red4561
			Blue8821 Blue10453 Blue337 Blue5603 Red7411 Red13679 Red2761 Red9701
			Blue14911 Blue3079 Red8111 Red16651
			WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/tests/Clocks")
		add_test(NAME ClockValidation COMMAND ClockTests
			Blue3035180 Red59852748 Red24204016 Blue98601756 Blue69701652
			Red9201747 Red8781001 Blue97724519 Blue78637492 Red6921351
			Red22586115 Blue5890399 Blue23247119 Red49111620 Red29175523
			Blue3285196 Blue51787667 Red42609703 Red90262194 Blue17335094
			Red143395323 Blue416105909 Blue1615708999 Red1730471313 Red1903205691
			Blue863251796 Blue578916159 Red1563593524 Red694706850 Blue1140989885
			Blue818679717 Red180481761 Red1369883063 Blue1247229255 Blue893432770
			Red1679502068 Red1330641091 Blue1055439802 Blue280163009 Red1459747356
			Red1482979916 Blue282045301 Blue377756163 Red978975774
			WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/tests/Clocks")
		set_tests_properties(ClockValidation PROPERTIES TIMEOUT 120)
	else()
		add_test(NAME ${Suite} COMMAND ${Suite}Tests)
	endif()
	set_tests_properties(${Suite} PROPERTIES TIMEOUT 120)
endforeach()
target_sources(ChineseTests PRIVATE app/Chinese.cpp)
target_sources(LightingTests PRIVATE app/Lighting.cpp)
target_link_libraries(LightingTests PRIVATE InterfaceRenderer)
set_tests_properties(Integration PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
install(FILES Samples/Runway.map.json Samples/Blue.mod.json DESTINATION Samples)
add_test(NAME NativeDesktop COMMAND Onslaught2 --probe)
set_tests_properties(NativeDesktop PROPERTIES TIMEOUT 90)
configure_file(cmake/InstallRuntime.cmake.in "${CMAKE_BINARY_DIR}/InstallRuntime.cmake" @ONLY)
install(SCRIPT "${CMAKE_BINARY_DIR}/InstallRuntime.cmake")
set(CMAKE_INSTALL_UCRT_LIBRARIES FALSE)
set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION ".")
include(InstallRequiredSystemLibraries)
install(FILES third_party/DirectX-Headers/LICENSE DESTINATION Licenses/DirectX-Headers)
install(FILES third_party/nlohmann/LICENSE.MIT DESTINATION Licenses/nlohmann)
install(FILES third_party/imgui/LICENSE.txt DESTINATION Licenses/ImGui)
set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_NAME "Onslaught2")
set(CPACK_PACKAGE_FILE_NAME "Onslaught2")
set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}/packages")
set(CPACK_SOURCE_GENERATOR ZIP)
set(CPACK_SOURCE_PACKAGE_FILE_NAME "Onslaught2-Source")
string(REGEX QUOTE SourceRootPattern "${CMAKE_CURRENT_SOURCE_DIR}")
set(CPACK_VERBATIM_VARIABLES TRUE)
set(CPACK_SOURCE_IGNORE_FILES
	"^${SourceRootPattern}/(build|bin|docs|Input|[.]pipeline|[.]git|[.]vs|[.]codex)(/|$)"
	"^${SourceRootPattern}/(CMakeUserPresets[.]json|Notice[.]md)$"
	"/__pycache__/" "[.](user|pyc)$")
include(CPack)
