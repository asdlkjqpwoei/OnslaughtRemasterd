# Use the upstream release without an extra project in the two-project VS solution.
# Offline builds can point OnslaughtYamlArchive at the same verified tarball.
set(YamlTag yaml-cpp-0.9.0)
set(YamlHash 25cb043240f828a8c51beb830569634bc7ac603978e0f69d6b63558dadefd49a)
find_program(VcpkgProgram vcpkg NO_CACHE)
get_filename_component(VcpkgDirectory "${VcpkgProgram}" DIRECTORY)
find_file(OnslaughtYamlArchive "jbeder-yaml-cpp-${YamlTag}.tar.gz"
	HINTS ENV VCPKG_DOWNLOADS "$ENV{VCPKG_ROOT}/downloads" "${VcpkgDirectory}/downloads"
	DOC "Path to the unmodified yaml-cpp 0.9.0 release archive" NO_DEFAULT_PATH)
if(NOT OnslaughtYamlArchive)
	set(OnslaughtYamlArchive "${CMAKE_BINARY_DIR}/${YamlTag}.tar.gz")
	file(DOWNLOAD "https://github.com/jbeder/yaml-cpp/archive/refs/tags/${YamlTag}.tar.gz"
		"${OnslaughtYamlArchive}" EXPECTED_HASH "SHA256=${YamlHash}" TLS_VERIFY ON)
endif()
file(SHA256 "${OnslaughtYamlArchive}" ActualHash)
if(NOT ActualHash STREQUAL YamlHash)
	message(FATAL_ERROR "Incorrect yaml-cpp release archive: ${OnslaughtYamlArchive}")
endif()
set(YamlRoot "${CMAKE_BINARY_DIR}/deps/yaml-cpp-${YamlTag}")
if(NOT EXISTS "${YamlRoot}/.extracted")
	file(ARCHIVE_EXTRACT INPUT "${OnslaughtYamlArchive}" DESTINATION "${CMAKE_BINARY_DIR}/deps"
		PATTERNS "yaml-cpp-${YamlTag}/include/*" "yaml-cpp-${YamlTag}/src/*" "yaml-cpp-${YamlTag}/LICENSE")
	file(TOUCH "${YamlRoot}/.extracted")
endif()
file(GLOB YamlSources "${YamlRoot}/src/*.cpp")
source_group("third_party/yaml-cpp" FILES ${YamlSources})
foreach(Target Onslaught2 Onslaught2Test)
	target_sources(${Target} PRIVATE ${YamlSources})
	target_include_directories(${Target} SYSTEM PRIVATE "${YamlRoot}/include" "${YamlRoot}/src")
	target_compile_definitions(${Target} PRIVATE YAML_CPP_STATIC_DEFINE YAML_CPP_NO_CONTRIB)
endforeach()
install(FILES "${YamlRoot}/LICENSE" DESTINATION Licenses/yaml-cpp)
