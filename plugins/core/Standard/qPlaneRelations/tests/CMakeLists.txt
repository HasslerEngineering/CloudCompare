project( qPlaneRelationsTests )

# R1: standalone unit tests for the RelationEngine. Deliberately independent of the Qt
# plugin target (PLUGIN_STANDARD_QPLANE_RELATIONS) -- links only CCCoreLib (for CCGeom.h),
# no Qt, no qCC, no external test framework (see TestRunner.h; pattern: SeededPlane T10).
add_executable( ${PROJECT_NAME}
	${CMAKE_CURRENT_LIST_DIR}/../src/RelationEngine.cpp
	${CMAKE_CURRENT_LIST_DIR}/../src/DxfCsvBuilder.cpp
	${CMAKE_CURRENT_LIST_DIR}/TestRunner.h
	${CMAKE_CURRENT_LIST_DIR}/main.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_relation_engine.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_dxf_csv_builder.cpp
)

target_link_libraries( ${PROJECT_NAME} PRIVATE CCCoreLib )

enable_testing()
add_test( NAME ${PROJECT_NAME} COMMAND ${PROJECT_NAME} )
