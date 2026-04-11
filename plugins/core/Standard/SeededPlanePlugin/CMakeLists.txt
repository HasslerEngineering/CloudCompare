option( PLUGIN_STANDARD_SEEDED_PLANE "Install SeededPlanePlugin" OFF )

if( PLUGIN_STANDARD_SEEDED_PLANE )
	project( SeededPlanePlugin )

	AddPlugin( NAME ${PROJECT_NAME} )

	add_subdirectory( include )
	add_subdirectory( src )
endif()
