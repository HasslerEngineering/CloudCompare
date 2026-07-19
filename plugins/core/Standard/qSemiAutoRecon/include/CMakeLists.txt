target_sources( ${PROJECT_NAME}
	PRIVATE
		${CMAKE_CURRENT_LIST_DIR}/qSemiAutoReconPlugin.h
		${CMAKE_CURRENT_LIST_DIR}/SemiAutoReconDialog.h
		${CMAKE_CURRENT_LIST_DIR}/PluginConfig.h
)

target_include_directories( ${PROJECT_NAME}
	PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}
)
