project( qPlaneRelationsTests )

# R1 (carried over from qPlaneRelations, executable name unchanged -- same non-renaming rule as
# SeededPlanePluginTests): standalone unit tests for the RelationEngine. Deliberately independent
# of the Qt plugin target (PLUGIN_STANDARD_QSEMI_AUTO_RECON) -- links only CCCoreLib (for
# CCGeom.h), no Qt, no qCC, no external test framework (see TestRunner.h).
add_executable( ${PROJECT_NAME}
	${CMAKE_CURRENT_LIST_DIR}/../src/RelationEngine.cpp
	${CMAKE_CURRENT_LIST_DIR}/../src/PlaneRegularizer.cpp
	${CMAKE_CURRENT_LIST_DIR}/../src/DxfCsvBuilder.cpp
	${CMAKE_CURRENT_LIST_DIR}/../src/WorkingFrame.cpp
	${CMAKE_CURRENT_LIST_DIR}/../src/EntityIdRegistry.cpp
	${CMAKE_CURRENT_LIST_DIR}/TestRunner.h
	${CMAKE_CURRENT_LIST_DIR}/main.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_relation_engine.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_plane_regularizer.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_dxf_csv_builder.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_dxf_units.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_working_frame.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_entity_id_registry.cpp
)

target_link_libraries( ${PROJECT_NAME} PRIVATE CCCoreLib )

enable_testing()
add_test( NAME ${PROJECT_NAME} COMMAND ${PROJECT_NAME} )
