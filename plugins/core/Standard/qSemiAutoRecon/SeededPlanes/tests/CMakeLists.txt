project( SeededPlanePluginTests )

# T10: standalone unit tests for PlaneFitter/RegionGrower. Deliberately independent of the Qt
# plugin target (PLUGIN_STANDARD_SEEDED_PLANE) -- links only CCCoreLib, no Qt, no qCC, no
# external test framework (see TestRunner.h).
add_executable( ${PROJECT_NAME}
	${CMAKE_CURRENT_LIST_DIR}/../src/PlaneFitter.cpp
	${CMAKE_CURRENT_LIST_DIR}/../src/RegionGrower.cpp
	${CMAKE_CURRENT_LIST_DIR}/../src/SeedGroupPalette.cpp
	${CMAKE_CURRENT_LIST_DIR}/TestRunner.h
	${CMAKE_CURRENT_LIST_DIR}/SyntheticClouds.h
	${CMAKE_CURRENT_LIST_DIR}/main.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_plane_fitter.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_dwell_warning.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_region_grower.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_seed_group_palette.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_seed_color_mapping.cpp
)

target_link_libraries( ${PROJECT_NAME} PRIVATE CCCoreLib )

enable_testing()
add_test( NAME ${PROJECT_NAME} COMMAND ${PROJECT_NAME} )
