cmake_minimum_required(VERSION 3.16)
project(ledgerbook VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(ledgerbook_lib
    src/csv.cpp
    src/order_book.cpp
    src/http_server.cpp
)
target_include_directories(ledgerbook_lib PUBLIC include)
target_compile_options(ledgerbook_lib PRIVATE -Wall -Wextra -Wpedantic)

add_executable(ledgerbook src/main.cpp)
target_link_libraries(ledgerbook PRIVATE ledgerbook_lib)

find_package(Threads REQUIRED)
target_link_libraries(ledgerbook PRIVATE Threads::Threads)

enable_testing()
add_executable(ledgerbook_tests tests/order_book_tests.cpp)
target_link_libraries(ledgerbook_tests PRIVATE ledgerbook_lib)
target_compile_options(ledgerbook_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME ledgerbook_tests COMMAND ledgerbook_tests)
