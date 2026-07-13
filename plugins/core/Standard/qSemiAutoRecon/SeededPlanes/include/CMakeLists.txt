target_sources( ${PROJECT_NAME}
	PRIVATE
		${CMAKE_CURRENT_LIST_DIR}/FittedPlane.h
		${CMAKE_CURRENT_LIST_DIR}/DwellWarning.h
		${CMAKE_CURRENT_LIST_DIR}/PlaneFitter.h
		${CMAKE_CURRENT_LIST_DIR}/RegionGrower.h
		${CMAKE_CURRENT_LIST_DIR}/SeedColorFeedbackManager.h
		${CMAKE_CURRENT_LIST_DIR}/SeedGroupPalette.h
		${CMAKE_CURRENT_LIST_DIR}/SeedManager.h
		${CMAKE_CURRENT_LIST_DIR}/SeededPlaneDialog.h
		${CMAKE_CURRENT_LIST_DIR}/SeededPlanePlugin.h
		${CMAKE_CURRENT_LIST_DIR}/SeedVisualizationManager.h
		${CMAKE_CURRENT_LIST_DIR}/SeedRegion.h
)

target_include_directories( ${PROJECT_NAME}
	PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}
)
