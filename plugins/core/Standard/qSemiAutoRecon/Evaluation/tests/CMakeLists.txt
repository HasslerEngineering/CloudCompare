project( EvaluationEngineTests )

# P08/E1b: standalone unit tests for the CC-free EvaluationEngine core. Deliberately independent
# of the Qt plugin target (PLUGIN_STANDARD_QSEMI_AUTO_RECON) -- links only CCCoreLib, no Qt, no
# qCC, no external test framework (same TestRunner.h pattern as SeededPlanePluginTests/
# qPlaneRelationsTests). EvaluationEngine.cpp consumes RelationEngine.h's
# isPointInsideConvexPolygon() (E1a) directly, so RelationEngine.cpp is compiled into this
# executable too (own TU, no link against the qPlaneRelationsTests/plugin targets) -- same
# "each standalone test executable compiles its own CC-free sources" precedent as SeededPlane's
# tests linking PlaneFitter.cpp/RegionGrower.cpp straight from ../src.
add_executable( ${PROJECT_NAME}
	${CMAKE_CURRENT_LIST_DIR}/../src/EvaluationEngine.cpp
	${CMAKE_CURRENT_LIST_DIR}/../../TrimRelations/src/RelationEngine.cpp
	${CMAKE_CURRENT_LIST_DIR}/TestRunner.h
	${CMAKE_CURRENT_LIST_DIR}/main.cpp
	${CMAKE_CURRENT_LIST_DIR}/test_evaluation_engine.cpp
)

target_include_directories( ${PROJECT_NAME}
	PRIVATE
		${CMAKE_CURRENT_LIST_DIR}/../../TrimRelations/include
)

target_link_libraries( ${PROJECT_NAME} PRIVATE CCCoreLib )

enable_testing()
add_test( NAME ${PROJECT_NAME} COMMAND ${PROJECT_NAME} )
