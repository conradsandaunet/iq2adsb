cmake_minimum_required(VERSION 3.16)
project(iq2adsb C)
set(CMAKE_C_STANDARD 11)
add_compile_options(-Wall -Wextra -Wconversion -Wshadow)

# Sanitizers in every build except -DCMAKE_BUILD_TYPE=Release
set(sanitize $<$<NOT:$<CONFIG:Release>>:-fsanitize=address,undefined>)
add_compile_options(${sanitize})
add_link_options(${sanitize})

add_library(adsb src/crc.c src/modes.c src/demod.c src/aircraft.c src/json.c)
target_include_directories(adsb PUBLIC src)
target_link_libraries(adsb PUBLIC m)

add_executable(iq2adsb src/main.c)
target_link_libraries(iq2adsb adsb)

enable_testing()
foreach(t test_crc test_modes test_demod test_aircraft test_json)
    add_executable(${t} tests/${t}.c)
    target_link_libraries(${t} adsb)
    add_test(NAME ${t} COMMAND ${t})
endforeach()
