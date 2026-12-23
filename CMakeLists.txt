cmake_minimum_required(VERSION 3.16)
project(adsb-sdr)
set(CMAKE_C_STANDARD 11)
add_compile_options(-Wall -Wextra -Wconversion -Wshadow -fsanitize=address,undefined)
add_link_options(-fsanitize=address,undefined)

add_library(adsb-sdr src/crc.c)
target_include_directories(adsb-sdr PUBLIC src)

enable_testing()
add_executable(test_crc tests/test_crc.c)sss
target_link_libraries(test_crc adsb-sdr)
add_test(NAME crc COMMAND test_crc)
