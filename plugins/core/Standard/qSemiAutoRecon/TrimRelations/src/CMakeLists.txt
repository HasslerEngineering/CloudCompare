target_sources( ${PROJECT_NAME}
	PRIVATE
		${CMAKE_CURRENT_LIST_DIR}/PlaneRelationsDialog.cpp
		${CMAKE_CURRENT_LIST_DIR}/RegularizeReportDialog.cpp
		${CMAKE_CURRENT_LIST_DIR}/DefineWorkingFrameDialog.cpp
		${CMAKE_CURRENT_LIST_DIR}/WorkingFrame.cpp
		${CMAKE_CURRENT_LIST_DIR}/EntityIdRegistry.cpp
		${CMAKE_CURRENT_LIST_DIR}/qPlaneRelations.cpp
		${CMAKE_CURRENT_LIST_DIR}/PlanarEntityAdapter.cpp
		${CMAKE_CURRENT_LIST_DIR}/PlaneRegularizer.cpp
		${CMAKE_CURRENT_LIST_DIR}/RelationEngine.cpp
		${CMAKE_CURRENT_LIST_DIR}/DxfCsvBuilder.cpp
		${CMAKE_CURRENT_LIST_DIR}/DxfExporter.cpp
)

# R12c (carried over from qPlaneRelations, still needed verbatim -- see AGENTS.md): without this,
# MSVC decodes these UTF-8-encoded .cpp source files (no BOM) using the current Windows ANSI code
# page for narrow string-literal ENCODING -- any Umlaut/Sonderzeichen typed directly into a
# tr()/QString literal would round-trip through the wrong codec before Qt's (UTF-8-assuming)
# QString(const char*) conversion ever sees it, corrupting it silently. Scoped to the whole
# qSemiAutoRecon target (M1 already applies /utf-8 nowhere else; this is the only source subset
# that needs it) -- see M2 in docs/session-handoff.md.
if( MSVC )
	target_compile_options( ${PROJECT_NAME} PRIVATE /utf-8 )
endif()
