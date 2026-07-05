project( qPlaneRelationsFacetExperiment )

# R10-V0: throwaway decision-support experiment (ccFacet::Create() input fidelity), NOT part of
# the standard plugin build/install and NOT linked into the CC-free qPlaneRelationsTests suite
# (which must stay qCC_db-free -- see tests/CMakeLists.txt). Needs qCC_db for ccFacet/
# ccPointCloud/ccPolyline, hence its own executable rather than a test case.
add_executable( ${PROJECT_NAME}
	${CMAKE_CURRENT_LIST_DIR}/facet_experiment.cpp
)

target_link_libraries( ${PROJECT_NAME} PRIVATE QCC_DB_LIB )
