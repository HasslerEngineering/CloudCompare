project( qPlaneRelationsFacetExperiment )

# R10-V0: throwaway decision-support experiment (ccFacet::Create() input fidelity), NOT part of
# the standard plugin build/install and NOT linked into the CC-free qPlaneRelationsTests suite
# (which must stay qCC_db-free -- see tests/CMakeLists.txt). Needs qCC_db for ccFacet/
# ccPointCloud/ccPolyline, hence its own executable rather than a test case.
# R10e/V22: also compiles RelationEngine.cpp directly (CC-free, same pattern as
# tests/CMakeLists.txt) so this experiment can drive trimConvexPolygon() on a real
# ccFacet::Create() round-trip -- the qPlaneRelationsTests suite deliberately never touches
# qCC_db, so that reproduction can't live there.
add_executable( ${PROJECT_NAME}
	${CMAKE_CURRENT_LIST_DIR}/facet_experiment.cpp
	${CMAKE_CURRENT_LIST_DIR}/../src/RelationEngine.cpp
)

target_include_directories( ${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../include )
target_link_libraries( ${PROJECT_NAME} PRIVATE QCC_DB_LIB )
