option( PLUGIN_STANDARD_SEEDED_PLANE "Install SeededPlanePlugin" OFF )
option( PLUGIN_STANDARD_SEEDED_PLANE_TESTS "Build standalone unit tests for SeededPlanePlugin's PlaneFitter/RegionGrower (CCCoreLib only, no Qt/qCC)" OFF )

if( PLUGIN_STANDARD_SEEDED_PLANE )
	project( SeededPlanePlugin )

	AddPlugin( NAME ${PROJECT_NAME} )

	add_subdirectory( include )
	add_subdirectory( src )
endif()

if( PLUGIN_STANDARD_SEEDED_PLANE_TESTS )
	add_subdirectory( tests )
endif()
