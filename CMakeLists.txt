cmake_minimum_required(VERSION 3.10)
project(threadPool VERSION 1.0.0 LANGUAGES C)

#===========================================================================
# 依赖: linkedList (动态库)
#
# 用法:
#   cmake .. -DLINKEDLIST_ROOT=/path/to/linkedList
#   linkedList 提供 include/list.h 和 liblinkedlist.so
#===========================================================================
set(LINKEDLIST_ROOT "" CACHE PATH "linkedList 安装或构建目录")

find_path(LINKEDLIST_INCLUDE_DIR list.h
    HINTS ${LINKEDLIST_ROOT}/include
    PATHS /usr/include /usr/local/include
)

find_library(LINKEDLIST_LIBRARY linkedlist
    HINTS ${LINKEDLIST_ROOT}/build ${LINKEDLIST_ROOT}/lib
    PATHS /usr/lib /usr/local/lib
)

if ((NOT LINKEDLIST_INCLUDE_DIR) OR (NOT LINKEDLIST_LIBRARY))
    message(FATAL_ERROR
        "linkedList not found. "
        "Install linkedList or set LINKEDLIST_ROOT to its build/install directory.\n"
        "  cmake .. -DLINKEDLIST_ROOT=/path/to/linkedList")
endif()

add_library(linkedList SHARED IMPORTED)
set_target_properties(linkedList PROPERTIES
    IMPORTED_LOCATION ${LINKEDLIST_LIBRARY}
    INTERFACE_INCLUDE_DIRECTORIES ${LINKEDLIST_INCLUDE_DIR}
)

#===========================================================================
# 库: libthreadpool (静态库)
#===========================================================================
add_library(threadpool STATIC
    src/thread_pool.c
)

target_include_directories(threadpool PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(threadpool PUBLIC linkedList pthread)

target_compile_options(threadpool PRIVATE
    -Wall -Wextra -Werror
    -Wdeclaration-after-statement
    -O2
    -std=c11
)

#===========================================================================
# 示例: pool_demo
#===========================================================================
add_executable(pool_demo
    examples/pool_demo.c
)
target_link_libraries(pool_demo PRIVATE threadpool)

#===========================================================================
# 单元测试
#===========================================================================
add_executable(test_thread_pool
    tests/test_thread_pool.c
)
target_link_libraries(test_thread_pool PRIVATE threadpool)

target_include_directories(test_thread_pool PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
)

target_compile_options(test_thread_pool PRIVATE
    -Wall -Wextra -O0 -g
)

#===========================================================================
# 安装规则
#===========================================================================
install(TARGETS threadpool
    ARCHIVE DESTINATION lib
)
install(DIRECTORY include/
    DESTINATION include
)
