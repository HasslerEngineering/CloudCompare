option( PLUGIN_STANDARD_QPLANE_RELATIONS "Install qPlaneRelations plugin" OFF )
option( PLUGIN_STANDARD_QPLANE_RELATIONS_TESTS "Build standalone unit tests for qPlaneRelations' RelationEngine (no Qt/qCC)" OFF )
# R10-V0: a throwaway, qCC_db-bound decision-support experiment for R10 (ccFacet::Create()
# fidelity check) -- deliberately its own option/target, NOT part of the CC-free
# qPlaneRelationsTests suite above and NOT part of the standard plugin build/install (same
# "own OFF-by-default option, own subdirectory" pattern qMPlane uses for its Qt/qCC_db-bound
# test target). See projectPlan.md "R10-Vorentscheidungen" for the resulting decision.
option( PLUGIN_STANDARD_QPLANE_RELATIONS_FACET_EXPERIMENT "Build the throwaway ccFacet::Create() fidelity experiment for R10 (needs qCC_db, not part of the standard build)" OFF )

if( PLUGIN_STANDARD_QPLANE_RELATIONS )
	project( qPlaneRelations )

	AddPlugin( NAME ${PROJECT_NAME} )

	add_subdirectory( include )
	add_subdirectory( src )
endif()

if( PLUGIN_STANDARD_QPLANE_RELATIONS_TESTS )
	add_subdirectory( tests )
endif()

if( PLUGIN_STANDARD_QPLANE_RELATIONS_FACET_EXPERIMENT )
	add_subdirectory( experiments )
endif()
