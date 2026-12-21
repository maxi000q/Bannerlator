cmake_minimum_required(VERSION 3.22.1)

project(ZinkProbe C)

add_executable(libzinkprobe.so
        zinkprobe.c
)

target_compile_options(libzinkprobe.so PRIVATE
        -Wall
        -fvisibility=hidden
        -fPIE
)

target_link_options(libzinkprobe.so PRIVATE
        -fPIE -pie
        -Wl,--gc-sections
        -Wl,-z,now
        "$<$<NOT:$<CONFIG:Debug>>:-Wl,--strip-all>"
)

target_link_libraries(libzinkprobe.so PRIVATE log dl)
