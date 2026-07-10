option( PLUGIN_STANDARD_QSEMI_AUTO_RECON "Install qSemiAutoRecon (Semi-Automatic Surface Reconstruction) plugin" OFF )
option( PLUGIN_STANDARD_QSEMI_AUTO_RECON_TESTS "Build standalone unit tests for qSemiAutoRecon's Seeded Planes engine (PlaneFitter/RegionGrower, CCCoreLib only, no Qt/qCC)" OFF )

# M1: single point of truth for the plugin's CMake target/project name. The Arbeitstitel
# "qSemiAutoRecon" is PROVISIONAL (Maintainer-Feedback aussteht, siehe docs/projectPlan.md) --
# a later rename only needs to change this one line plus the QSAR_PLUGIN_NAME #define in
# include/qSemiAutoReconPlugin.h (the other in-code name reference) and the two static resource
# files info.json/qSemiAutoRecon.qrc (not templated, same convention every other plugin in this
# repo uses -- see docs/projectPlan.md "Namens-Isolation").
if( PLUGIN_STANDARD_QSEMI_AUTO_RECON )
	project( qSemiAutoRecon )

	AddPlugin( NAME ${PROJECT_NAME} )

	add_subdirectory( include )
	add_subdirectory( src )
	add_subdirectory( SeededPlanes/include )
	add_subdirectory( SeededPlanes/src )
endif()

if( PLUGIN_STANDARD_QSEMI_AUTO_RECON_TESTS )
	add_subdirectory( SeededPlanes/tests )
endif()
