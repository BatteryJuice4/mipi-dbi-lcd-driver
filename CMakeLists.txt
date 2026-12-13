# mipi-dbi-lcd-driver — common color TFT panels (ILI9341, ST7789, ILI9488) over SPI.
cmake_minimum_required(VERSION 3.13)
project(mipi_dbi_lcd_driver C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# The library: pure C, no platform dependencies. Add it to your firmware and implement the
# dbi_bus_t callbacks for your MCU; see README.md and examples/.
add_library(dbi_lcd STATIC src/dbi_lcd.c)
target_include_directories(dbi_lcd PUBLIC include)

# Host unit test (commands, waits, turning, pixel formats) against a fake chip. Opt out
# with -DDBI_LCD_BUILD_TESTS=OFF.
option(DBI_LCD_BUILD_TESTS "Build the host unit test" ON)
if(DBI_LCD_BUILD_TESTS)
    enable_testing()
    add_executable(test_dbi_lcd test/test_dbi_lcd.c)
    target_link_libraries(test_dbi_lcd PRIVATE dbi_lcd)
    target_include_directories(test_dbi_lcd PRIVATE test)
    if(NOT MSVC)
        target_compile_options(test_dbi_lcd PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME test_dbi_lcd COMMAND test_dbi_lcd)
endif()
