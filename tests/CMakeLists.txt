include(GoogleTest)

add_executable(
    cubecore_tests
    build_info_test.cpp
    model/face_move_test.cpp
    model/rubiks_cube_model_test.cpp
    model/facelets_test.cpp
    model/model_agreement_test.cpp
    model/rubiks_cube_bitboard_test.cpp
    notation/notation_test.cpp
    notation/scramble_test.cpp
    render/net_test.cpp
    search/depth_8_solvers_test.cpp
    search/move_pruning_test.cpp
    search/solver_test.cpp
    util/split_mix64_test.cpp
    util/statistics_test.cpp
    support/sticker_geometry.cpp
    support/true_distance.cpp)
target_link_libraries(cubecore_tests PRIVATE cubecore::cubecore GTest::gtest_main)
rcs_configure_target(cubecore_tests)

# PRE_TEST: list the tests when ctest runs, not at build time, so building never has to start
# an instrumented binary.
gtest_discover_tests(cubecore_tests DISCOVERY_MODE PRE_TEST)

# Smoke tests for the CLI: the binary starts, parses arguments and does the right thing.
add_test(NAME cli.version COMMAND cubesolver --version)
set_tests_properties(cli.version PROPERTIES PASS_REGULAR_EXPRESSION "^${PROJECT_VERSION}")

add_test(NAME cli.info COMMAND cubesolver info)
set_tests_properties(cli.info PROPERTIES PASS_REGULAR_EXPRESSION "build type +${CMAKE_BUILD_TYPE}")

add_test(NAME cli.requires_subcommand COMMAND cubesolver)
set_tests_properties(cli.requires_subcommand PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.show.solved COMMAND cubesolver show --color never)
set_tests_properties(cli.show.solved PROPERTIES PASS_REGULAR_EXPRESSION "Solved: yes")

add_test(NAME cli.show.scramble_and_back
         COMMAND cubesolver show --color never --scramble "R U R' U' U R U' R'")
set_tests_properties(cli.show.scramble_and_back PROPERTIES PASS_REGULAR_EXPRESSION "Solved: yes")

add_test(NAME cli.show.facelets COMMAND cubesolver show --color never --facelets -s "U")
set_tests_properties(cli.show.facelets PROPERTIES PASS_REGULAR_EXPRESSION
                     "Facelets: UUUUUUUUUBBBRRRRRR")

add_test(NAME cli.show.bad_notation COMMAND cubesolver show --scramble "R U X")
set_tests_properties(cli.show.bad_notation PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.scramble.seeded COMMAND cubesolver scramble --seed 42 --length 10)
set_tests_properties(cli.scramble.seeded PROPERTIES PASS_REGULAR_EXPRESSION
                     "^R2 U L R' F' L' R' F' D U")

# Five moves. (CMake regexes have no {n} repetition, so the pattern is spelled out.)
set(_move "[URFDLB][2']?")
add_test(NAME cli.scramble.random COMMAND cubesolver scramble -n 5)
set_tests_properties(cli.scramble.random PROPERTIES PASS_REGULAR_EXPRESSION
                     "${_move} ${_move} ${_move} ${_move} ${_move}\n")

# Every algorithm finds the same 5-move solution here.
foreach(_algo bfs bidir dfs iddfs)
    add_test(NAME cli.solve.${_algo} COMMAND cubesolver solve --algo ${_algo} -s "R U F D' L")
    set_tests_properties(cli.solve.${_algo} PROPERTIES PASS_REGULAR_EXPRESSION
                         "Solution:  L' D F' U' R' .5 moves")
endforeach()

foreach(_model 1d 3d)
    add_test(NAME cli.solve.model_${_model} COMMAND cubesolver solve --model ${_model} -s "R U F")
    set_tests_properties(cli.solve.model_${_model} PROPERTIES PASS_REGULAR_EXPRESSION
                         "Solution:  F' U' R' .3 moves, shortest possible")
endforeach()

add_test(NAME cli.solve.already_solved COMMAND cubesolver solve -s "R R'")
set_tests_properties(cli.solve.already_solved PROPERTIES PASS_REGULAR_EXPRESSION
                     "already solved. .0 moves")

add_test(NAME cli.solve.depth_limit COMMAND cubesolver solve -s "R U F" --max-depth 2)
set_tests_properties(cli.solve.depth_limit PROPERTIES PASS_REGULAR_EXPRESSION
                     "none .no solution within the depth limit")

add_test(NAME cli.solve.node_limit COMMAND cubesolver solve -s "R U F D L" --max-nodes 1234)
set_tests_properties(cli.solve.node_limit PROPERTIES PASS_REGULAR_EXPRESSION "Nodes:     1,234")

add_test(NAME cli.solve.unsolved_exit_code COMMAND cubesolver solve -s "R U F" --max-depth 2)
set_tests_properties(cli.solve.unsolved_exit_code PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.solve.unknown_algorithm COMMAND cubesolver solve --algo astar -s "R")
set_tests_properties(cli.solve.unknown_algorithm PROPERTIES WILL_FAIL TRUE)

# Four moves instead of eight, so it's quick even in a sanitizer build.
add_test(NAME cli.bench.quick
         COMMAND cubesolver bench --claim depth8 --distance 4 --count 3 --threads 2
                 --csv "${CMAKE_CURRENT_BINARY_DIR}/bench_quick.csv")
set_tests_properties(cli.bench.quick PROPERTIES PASS_REGULAR_EXPRESSION
                     "bidir +1 .*dfs +2 .*iddfs +2 .*Not a test of the claim")

add_test(NAME cli.bench.unknown_claim COMMAND cubesolver bench --claim depth99)
set_tests_properties(cli.bench.unknown_claim PROPERTIES WILL_FAIL TRUE)
