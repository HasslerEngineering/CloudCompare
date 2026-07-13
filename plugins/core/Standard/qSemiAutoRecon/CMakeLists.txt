option( PLUGIN_STANDARD_QSEMI_AUTO_RECON "Install qSemiAutoRecon (Semi-Automatic Surface Reconstruction) plugin" OFF )
option( PLUGIN_STANDARD_QSEMI_AUTO_RECON_TESTS "Build standalone unit tests for qSemiAutoRecon's Seeded Planes and Trim & Relations engines (CCCoreLib only, no Qt/qCC)" OFF )
# M2: carried over from qPlaneRelations' PLUGIN_STANDARD_QPLANE_RELATIONS_FACET_EXPERIMENT --
# throwaway, qCC_db-bound decision-support experiment (ccFacet::Create() fidelity), own
# option/subdirectory, not part of the standard plugin build/install (see TrimRelations/
# experiments/CMakeLists.txt).
option( PLUGIN_STANDARD_QSEMI_AUTO_RECON_FACET_EXPERIMENT "Build the throwaway ccFacet::Create() fidelity experiment for Trim & Relations (needs qCC_db, not part of the standard build)" OFF )

# M1: single point of truth for the plugin's CMake target/project name. The Arbeitstitel
# "qSemiAutoRecon" is PROVISIONAL (Maintainer-Feedback aussteht, siehe docs/projectPlan.md) --
# a later rename only needs to change this one line plus the QSAR_PLUGIN_NAME #define in
# include/qSemiAutoReconPlugin.h (the other in-code name reference) and the two static resource
# files info.json/qSemiAutoRecon.qrc (not templated, same convention every other plugin in this
# repo uses -- see docs/projectPlan.md "Namens-Isolation").
if( PLUGIN_STANDARD_QSEMI_AUTO_RECON )
	project( qSemiAutoRecon )

	AddPlugin( NAME ${PROJECT_NAME} )

	# M2: carried over from qPlaneRelations' R13 DXF export -- links `dxflib` directly (see
	# docs/session-handoff.md "R13-Kickoff: V50" for why: DxfFilter assigns layers per entity,
	# not per category, and libs/qCC_io may not be modified). Degrades gracefully
	# (DxfExporter::IsSupported() == false) if dxflib is off.
	if( NOT OPTION_USE_DXF_LIB )
		message( WARNING "qSemiAutoRecon's Trim & Relations DXF export (R13) needs dxflib support! (enable OPTION_USE_DXF_LIB)" )
	else()
		# Plain (non-keyword) signature: AddPlugin() already links this target with the plain
		# signature (CCCoreLib/CCPluginAPI/CCPluginStub, plugins/cmake/Plugins.cmake) -- CMake
		# forbids mixing plain and keyword target_link_libraries() calls on the same target.
		target_link_libraries( ${PROJECT_NAME} dxflib )
	endif()

	add_subdirectory( include )
	add_subdirectory( src )
	add_subdirectory( SeededPlanes/include )
	add_subdirectory( SeededPlanes/src )
	add_subdirectory( TrimRelations/include )
	add_subdirectory( TrimRelations/src )
	# E1b (P08): Evaluation/'s EvaluationEngine (CC-free core) consumes TrimRelations/include's
	# RelationEngine.h (E1a's isPointInsideConvexPolygon()) and EvaluationAdapter (qCC_db-bound
	# shell) consumes PlanarEntityAdapter.h -- both already on this target's include path via the
	# two add_subdirectory() calls above (target_include_directories() accumulates per-target, not
	# per-subdirectory), so no extra include path wiring is needed here.
	add_subdirectory( Evaluation/include )
	add_subdirectory( Evaluation/src )
endif()

if( PLUGIN_STANDARD_QSEMI_AUTO_RECON_TESTS )
	add_subdirectory( SeededPlanes/tests )
	add_subdirectory( TrimRelations/tests )
	add_subdirectory( Evaluation/tests )
endif()

if( PLUGIN_STANDARD_QSEMI_AUTO_RECON_FACET_EXPERIMENT )
	add_subdirectory( TrimRelations/experiments )
endif()
