target_sources( ${PROJECT_NAME}
	PRIVATE
		${CMAKE_CURRENT_LIST_DIR}/PlaneRelationsDialog.cpp
		${CMAKE_CURRENT_LIST_DIR}/qPlaneRelations.cpp
		${CMAKE_CURRENT_LIST_DIR}/PlanarEntityAdapter.cpp
		${CMAKE_CURRENT_LIST_DIR}/RelationEngine.cpp
		${CMAKE_CURRENT_LIST_DIR}/DxfCsvBuilder.cpp
		${CMAKE_CURRENT_LIST_DIR}/DxfExporter.cpp
)

# R12c: without this, MSVC decodes this plugin's UTF-8-encoded .cpp source files (no BOM) using
# the current Windows ANSI code page for narrow string-literal ENCODING (source decoding and
# execution-charset encoding are two separate MSVC steps) -- any Umlaut/Sonderzeichen typed
# directly into a future tr()/QString literal would then round-trip through the wrong codec
# before Qt's (UTF-8-assuming) QString(const char*) conversion ever sees it, corrupting it
# silently. Scoped to ONLY this plugin target (no repo-wide CMake change, see AGENTS.md Regel 7
# "keine Aenderungen an CloudCompare-Kern" and projectPlan.md R12c "falls das /utf-8-Flag
# repo-weite Auswirkungen haette: stoppen" -- it doesn't, this is target-local).
if( MSVC )
	target_compile_options( ${PROJECT_NAME} PRIVATE /utf-8 )
endif()
