target_sources( ${PROJECT_NAME}
	PRIVATE
		${CMAKE_CURRENT_LIST_DIR}/EvaluationEngine.h
		${CMAKE_CURRENT_LIST_DIR}/EvaluationAdapter.h
		${CMAKE_CURRENT_LIST_DIR}/EvaluationDialog.h
		${CMAKE_CURRENT_LIST_DIR}/EvaluationController.h
)

target_include_directories( ${PROJECT_NAME}
	PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}
)
