target_sources( ${PROJECT_NAME}
	PRIVATE
		${CMAKE_CURRENT_LIST_DIR}/PlanarEntityAdapter.h
		${CMAKE_CURRENT_LIST_DIR}/PlaneRegularizer.h
		${CMAKE_CURRENT_LIST_DIR}/PlaneRelationsDialog.h
		${CMAKE_CURRENT_LIST_DIR}/RegularizeReportDialog.h
		${CMAKE_CURRENT_LIST_DIR}/DefineWorkingFrameDialog.h
		${CMAKE_CURRENT_LIST_DIR}/WorkingFrame.h
		${CMAKE_CURRENT_LIST_DIR}/EntityIdRegistry.h
		${CMAKE_CURRENT_LIST_DIR}/qPlaneRelations.h
		${CMAKE_CURRENT_LIST_DIR}/RelationEngine.h
		${CMAKE_CURRENT_LIST_DIR}/DxfCsvBuilder.h
		${CMAKE_CURRENT_LIST_DIR}/DxfExporter.h
		${CMAKE_CURRENT_LIST_DIR}/DxfUnits.h
)

target_include_directories( ${PROJECT_NAME}
	PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}
)
