execute_process(COMMAND "${APP}" INPUT_FILE "${CMAKE_CURRENT_LIST_DIR}/menu.in"
  OUTPUT_VARIABLE log RESULT_VARIABLE status TIMEOUT 20 ENCODING UTF-8)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Menu returned ${status}")
endif()
foreach(fragment "格式不符" "[300]换乘站" "在 换乘站 换乘" "当前使用朴素"
    "客流已更新" "枢纽站排名" "孤立站 1 个" "连通分量 1 个"
    "运行时间须为正整数" "站点不存在" "[800]新站" "运行 9 分钟")
  string(FIND "${log}" "${fragment}" pos)
  if(pos LESS 0)
    message(FATAL_ERROR "Missing [${fragment}] in menu output:\n${log}")
  endif()
endforeach()
string(REGEX MATCHALL "方案二快 4 分钟，但多换乘 1 次" matches "${log}")
list(LENGTH matches n)
if(NOT n EQUAL 2)
  message(FATAL_ERROR "Expected two route comparisons.\n${log}")
endif()
message(STATUS "PASS: Chinese input, nine functions, algorithm switch and invalid edit rollback")

# 连续选功能时保留结果，回车或在录入中取消时才展开首页。
execute_process(COMMAND "${APP}" --demo INPUT_FILE "${CMAKE_CURRENT_LIST_DIR}/navigation.in"
  OUTPUT_VARIABLE demo RESULT_VARIABLE status TIMEOUT 20 ENCODING UTF-8)
string(ASCII 27 esc)
string(FIND "${demo}" "${esc}" ansi)
string(REGEX MATCHALL "地铁换乘路径查询系统" homes "${demo}")
list(LENGTH homes homeCount)
if(NOT status EQUAL 0 OR NOT ansi EQUAL -1 OR NOT homeCount EQUAL 3
   OR NOT demo MATCHES "在 C 换乘" OR NOT demo MATCHES "起终点相同"
   OR NOT demo MATCHES "两站之间暂无可达路径" OR demo MATCHES "格式不符")
  message(FATAL_ERROR "Unexpected menu navigation or terminal formatting:\n${demo}")
endif()
