option( PLUGIN_STANDARD_QPLANE_RELATIONS "Install qPlaneRelations plugin" OFF )
option( PLUGIN_STANDARD_QPLANE_RELATIONS_TESTS "Build standalone unit tests for qPlaneRelations' RelationEngine (no Qt/qCC)" OFF )

if( PLUGIN_STANDARD_QPLANE_RELATIONS )
	project( qPlaneRelations )

	AddPlugin( NAME ${PROJECT_NAME} )

	add_subdirectory( include )
	add_subdirectory( src )
endif()

if( PLUGIN_STANDARD_QPLANE_RELATIONS_TESTS )
	add_subdirectory( tests )
endif()
