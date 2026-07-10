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

	# R13: DXF export links `dxflib` directly (same precedent as qSRA's dxfProfilesExporter.cpp)
	# instead of going through qCC_io's DxfFilter -- see session-handoff.md "R13-Kickoff: V50"
	# for why (DxfFilter assigns layers per entity, not per category, and libs/qCC_io may not be
	# modified). Degrades gracefully (DxfExporter::IsSupported() == false) if dxflib is off.
	if( NOT OPTION_USE_DXF_LIB )
		message( WARNING "qPlaneRelations' DXF export (R13) needs dxflib support! (enable OPTION_USE_DXF_LIB)" )
	else()
		# Plain (non-keyword) signature: AddPlugin() already links this target with the plain
		# signature (CCCoreLib/CCPluginAPI/CCPluginStub, plugins/cmake/Plugins.cmake) -- CMake
		# forbids mixing plain and keyword target_link_libraries() calls on the same target.
		target_link_libraries( ${PROJECT_NAME} dxflib )
	endif()

	add_subdirectory( include )
	add_subdirectory( src )
endif()

if( PLUGIN_STANDARD_QPLANE_RELATIONS_TESTS )
	add_subdirectory( tests )
endif()

if( PLUGIN_STANDARD_QPLANE_RELATIONS_FACET_EXPERIMENT )
	add_subdirectory( experiments )
endif()
