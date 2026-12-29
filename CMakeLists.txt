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

# Both executables compile the same simulation and ImGui sources directly.
file(GLOB GameFiles CONFIGURE_DEPENDS Game/*.cpp Game/*.h)
set(ImGuiFiles third_party/imgui/imgui.cpp third_party/imgui/imgui_draw.cpp
	third_party/imgui/imgui_tables.cpp third_party/imgui/imgui_widgets.cpp)
file(GLOB ClientFiles CONFIGURE_DEPENDS app/*.cpp app/*.h
	render/*.cpp render/*.h)
file(GLOB SoundClips CONFIGURE_DEPENDS assets/*.wav)
set(Samples Samples/Runway.map.json Samples/Blue.mod.json)
set_source_files_properties(${Samples} ${SoundClips} PROPERTIES HEADER_FILE_ONLY TRUE VS_TOOL_OVERRIDE None)
set_property(SOURCE assets/Media.rc APPEND PROPERTY OBJECT_DEPENDS "${SoundClips}")
add_executable(Onslaught2 WIN32 ${ClientFiles} ${GameFiles} ${ImGuiFiles} third_party/imgui/backends/imgui_impl_dx12.cpp
	app/app.manifest assets/Media.rc ${SoundClips} ${Samples})
source_group(TREE "${PROJECT_SOURCE_DIR}" FILES ${ClientFiles} ${GameFiles} ${ImGuiFiles} ${SoundClips} ${Samples}
	third_party/imgui/backends/imgui_impl_dx12.cpp app/app.manifest assets/Media.rc)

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
source_group(TREE "${PROJECT_SOURCE_DIR}" FILES ${GameShaders})
set_source_files_properties(${GameShaders} PROPERTIES HEADER_FILE_ONLY TRUE VS_TOOL_OVERRIDE None)
target_sources(Onslaught2 PRIVATE ${GameShaders})
CompileGameShader(Terrain Terrain cs_5_0 TerrainBytecode)
CompileGameShader(ParticleShader Emit cs_5_0 EmitBytecode)
CompileGameShader(ParticleShader Expand vs_5_0 ExpandBytecode)
CompileGameShader(ParticleShader Shade ps_5_0 ShadeBytecode)
target_include_directories(Onslaught2 PRIVATE "${ShaderDir}" render assets
	third_party/DirectX-Headers/include third_party/DirectX-Headers/include/directx)
target_link_libraries(Onslaught2 PRIVATE windowsapp user32 ole32 windowscodecs d3d12 d3dcompiler dxgi dxguid
	xaudio2 shell32 comdlg32 comctl32)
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
include(tests/Tests.cmake)
include(cmake/Yaml.cmake)

set(GameData Data/Battle.yaml Data/Catalog.yaml Data/Fields.yaml Data/Levels.yaml Data/Strings.csv)
set_source_files_properties(${GameData} PROPERTIES HEADER_FILE_ONLY TRUE VS_TOOL_OVERRIDE None)
source_group(TREE "${PROJECT_SOURCE_DIR}" FILES ${GameData})
install(FILES ${GameData} DESTINATION Data)

foreach(Target Onslaught2 Onslaught2Test)
	target_sources(${Target} PRIVATE ${GameData})
	get_target_property(Output ${Target} RUNTIME_OUTPUT_DIRECTORY)
	foreach(Item IN LISTS GameData)
		set(Copy "${Output}/$<CONFIG>/${Item}")
		add_custom_command(OUTPUT "${Copy}"
			COMMAND "${CMAKE_COMMAND}" -E make_directory "${Output}/$<CONFIG>/Data"
			COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PROJECT_SOURCE_DIR}/${Item}" "${Copy}"
			DEPENDS "${PROJECT_SOURCE_DIR}/${Item}" VERBATIM)
		target_sources(${Target} PRIVATE "${Copy}")
	endforeach()
	target_include_directories(${Target} PRIVATE app Game third_party third_party/imgui)
	# ImGui's allocation inspector writes to the global UI context even for detached
	# draw lists on Release workers. Keep it in Debug only.
	target_compile_definitions(${Target} PRIVATE "$<$<CONFIG:Release>:IMGUI_DISABLE_DEBUG_TOOLS>")
endforeach()

install(FILES ${Samples} DESTINATION Samples)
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

# Keep just the two application projects in the generator's single solution.
# The utility .vcxproj files remain available to CMake and ZERO_CHECK.
set(SolutionCommand "${CMAKE_COMMAND}" "-DBuildRoot=${CMAKE_BINARY_DIR}" -P "${PROJECT_SOURCE_DIR}/cmake/Solution.cmake")
if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.3)
	cmake_instrumentation(API_VERSION 1 DATA_VERSION 1 HOOKS postGenerate CALLBACK ${SolutionCommand})
else()
	# CMake 4.2 has no stable postGenerate hook. Pipeline Open also runs this before launching VS.
	add_custom_command(TARGET Onslaught2 PRE_BUILD COMMAND ${SolutionCommand} VERBATIM)
endif()
