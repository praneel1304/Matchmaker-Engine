cmake_minimum_required(VERSION 3.15)
project(matchmaker)




set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

#  optimization flags i have no idea what these are copied them from a very shady reddit page made my compiler insanely fast tho
if(MSVC)
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /O2 /Oi /Ot /DNDEBUG")
else()
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3 -march=native -DNDEBUG")
endif()

#dependencies
find_package(Python3 REQUIRED COMPONENTS Interpreter Development)
find_package(pybind11 CONFIG REQUIRED)

# targets
pybind11_add_module(matchmaker_engine
    src/matchmaker.cpp
    src/bindings.cpp
)

target_link_libraries(matchmaker_engine PRIVATE redis++ hiredis pthread)