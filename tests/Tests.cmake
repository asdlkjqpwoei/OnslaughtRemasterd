file(GLOB TestFiles CONFIGURE_DEPENDS tests/*.cpp tests/*.h)
file(GLOB ClockCases CONFIGURE_DEPENDS tests/Clocks/*.csv)
set_source_files_properties(${ClockCases} PROPERTIES HEADER_FILE_ONLY TRUE VS_TOOL_OVERRIDE None)
add_executable(Onslaught2Test ${TestFiles} ${ClockCases} ${GameFiles} ${ImGuiFiles}
	app/Chinese.cpp app/Lighting.cpp)
source_group(TREE "${PROJECT_SOURCE_DIR}" FILES ${TestFiles} ${ClockCases})
set_target_properties(Onslaught2Test PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests"
	VS_DEBUGGER_WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
	VS_DEBUGGER_COMMAND_ARGUMENTS Session)

foreach(Suite Combat Session Profile Integration Chinese Random Lighting)
	add_test(NAME ${Suite} COMMAND Onslaught2Test ${Suite})
	set_tests_properties(${Suite} PROPERTIES TIMEOUT 120)
endforeach()
set_tests_properties(Integration PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")

add_test(NAME Clock COMMAND Onslaught2Test Clock Blue2350 Blue6089 Red2350 Red3197 Red4561
	Blue8821 Blue10453 Blue337 Blue5603 Red7411 Red13679 Red2761 Red9701
	Blue14911 Blue3079 Red8111 Red16651
	WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/tests/Clocks")
add_test(NAME ClockValidation COMMAND Onslaught2Test Clock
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
set_tests_properties(Clock ClockValidation PROPERTIES TIMEOUT 120)

# Exercise the actual WinUI application and its installed runtime.
add_test(NAME NativeDesktop COMMAND Onslaught2 --probe)
set_tests_properties(NativeDesktop PROPERTIES TIMEOUT 90)
