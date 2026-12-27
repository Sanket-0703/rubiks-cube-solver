add_executable(cubecore_bench main.cpp cube_model_bench.cpp)
target_link_libraries(cubecore_bench PRIVATE cubecore::cubecore benchmark::benchmark)
rcs_configure_target(cubecore_bench)
