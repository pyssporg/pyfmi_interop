set(PYFMI_INTEROP_RUNTIME_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)

# The FMI 2.0 headers are owned by the installed pyfmi-interfaces package; this
# repository does not vendor a copy.  A caller may pass the directory directly
# (the Python builder does), otherwise resolve it through that package.
set(PYFMI_INTEROP_FMI2_INCLUDE_DIR "" CACHE PATH
    "Directory containing the FMI 2.0 headers (provided by pyfmi-interfaces).")
if(NOT PYFMI_INTEROP_FMI2_INCLUDE_DIR)
    set(_pyfmi_interop_fmi2_result 1)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        execute_process(
            COMMAND "${Python3_EXECUTABLE}" -c
                "import pathlib, pyfmi_interfaces; print(pathlib.Path(pyfmi_interfaces.fmi2_headers()[0]).parent)"
            OUTPUT_VARIABLE _pyfmi_interop_fmi2_dir
            RESULT_VARIABLE _pyfmi_interop_fmi2_result
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
    endif()
    if(NOT _pyfmi_interop_fmi2_result EQUAL 0 OR NOT _pyfmi_interop_fmi2_dir)
        message(FATAL_ERROR
            "FMI 2.0 headers not found. Install pyfmi-interfaces "
            "(pip install pyfmi-interfaces) or pass "
            "-DPYFMI_INTEROP_FMI2_INCLUDE_DIR=<directory containing fmi2Functions.h>.")
    endif()
    set(PYFMI_INTEROP_FMI2_INCLUDE_DIR "${_pyfmi_interop_fmi2_dir}" CACHE PATH
        "Directory containing the FMI 2.0 headers (provided by pyfmi-interfaces)."
        FORCE)
endif()

find_package(Threads REQUIRED)

# The static runtime owns the reusable runtime, the wire codec, and Channel.
# The FMI 2.0 facade is not part of this archive: a generated model brings its
# own pyfmi_interfaces shell, so keeping the old facade here would duplicate the
# FMI entry points.  The shared target below keeps the facade for external
# consumers that link pyfmi_interop_fmi2_cs directly.
add_library(pyfmi_interop_runtime STATIC
    src/model_runtime.cpp
    src/model_factory_default.cpp
    src/transport.cpp
    src/loopback_transport.cpp
    src/scheduler.cpp
    src/wire.cpp
    src/payload.cpp
    src/channel.cpp
)

target_include_directories(pyfmi_interop_runtime
    PUBLIC
        ${PYFMI_INTEROP_RUNTIME_INCLUDE_DIR}
        ${PYFMI_INTEROP_FMI2_INCLUDE_DIR}
)

target_compile_features(pyfmi_interop_runtime PUBLIC cxx_std_17)
set_target_properties(pyfmi_interop_runtime PROPERTIES POSITION_INDEPENDENT_CODE ON)
pyfmi_interop_configure_wire(pyfmi_interop_runtime)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pyfmi_interop_runtime PRIVATE -Wall -Wextra)
endif()

# The convenience shared target keeps the hand-written FMI facade so external
# consumers that link pyfmi_interop_fmi2_cs keep working.  Generated models do
# not use it; they compile their own pyfmi_interfaces shell.  The deterministic
# anchor anchors the target's own translation units; the rest of the runtime is
# whole-archive linked from pyfmi_interop_runtime.
set(PYFMI_INTEROP_FMI2_SHARED_ANCHOR
    "${CMAKE_CURRENT_BINARY_DIR}/fmi2_cs_shared_anchor.cpp")
if(NOT EXISTS "${PYFMI_INTEROP_FMI2_SHARED_ANCHOR}")
    file(WRITE "${PYFMI_INTEROP_FMI2_SHARED_ANCHOR}"
        "// Anchor translation unit for the convenience shared FMI facade.\n")
endif()

add_library(pyfmi_interop_fmi2_cs SHARED
    "${PYFMI_INTEROP_FMI2_SHARED_ANCHOR}"
    src/fmi2_cs_api.cpp
)

target_include_directories(pyfmi_interop_fmi2_cs
    PUBLIC
        ${PYFMI_INTEROP_RUNTIME_INCLUDE_DIR}
        ${PYFMI_INTEROP_FMI2_INCLUDE_DIR}
)

target_compile_features(pyfmi_interop_fmi2_cs PUBLIC cxx_std_17)
pyfmi_interop_configure_wire(pyfmi_interop_fmi2_cs)
# The whole-archive linker input below is a generator expression, which does
# not create a build dependency by itself; build the archive first.
add_dependencies(pyfmi_interop_fmi2_cs pyfmi_interop_runtime)

if(MSVC)
    target_link_options(
        pyfmi_interop_fmi2_cs
        PRIVATE
        "/WHOLEARCHIVE:$<TARGET_FILE:pyfmi_interop_runtime>"
    )
elseif(APPLE)
    target_link_libraries(
        pyfmi_interop_fmi2_cs
        PRIVATE
        "-Wl,-force_load,$<TARGET_FILE:pyfmi_interop_runtime>"
    )
else()
    target_link_libraries(
        pyfmi_interop_fmi2_cs
        PRIVATE
        "-Wl,--whole-archive"
        "$<TARGET_FILE:pyfmi_interop_runtime>"
        "-Wl,--no-whole-archive"
    )
endif()
target_link_libraries(pyfmi_interop_fmi2_cs PRIVATE Threads::Threads)
pyfmi_interop_link_transport_whole_archive(pyfmi_interop_fmi2_cs)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pyfmi_interop_fmi2_cs PRIVATE -Wall -Wextra)
endif()

if(BUILD_TESTING AND PYFMI_INTEROP_BUILD_TESTS)
    add_executable(pyfmi_interop_runtime_test
        tests/test_runtime.cpp
    )
    target_link_libraries(pyfmi_interop_runtime_test PRIVATE pyfmi_interop_runtime)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(pyfmi_interop_runtime_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME pyfmi_interop_runtime_test COMMAND pyfmi_interop_runtime_test)

    add_executable(pyfmi_interop_fmi2_api_test
        tests/test_fmi2_api.cpp
    )
    target_link_libraries(pyfmi_interop_fmi2_api_test PRIVATE pyfmi_interop_fmi2_cs)
    # Export the test's strong model factory so it interposes the weak default
    # definition shipped inside the shared facade.
    set_target_properties(pyfmi_interop_fmi2_api_test PROPERTIES ENABLE_EXPORTS ON)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(pyfmi_interop_fmi2_api_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME pyfmi_interop_fmi2_api_test COMMAND pyfmi_interop_fmi2_api_test)

    add_executable(pyfmi_interop_wire_test
        tests/test_wire.cpp
    )
    target_link_libraries(pyfmi_interop_wire_test PRIVATE pyfmi_interop_runtime)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(pyfmi_interop_wire_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME pyfmi_interop_wire_test COMMAND pyfmi_interop_wire_test)

    add_executable(pyfmi_interop_transport_test
        tests/test_transport.cpp
    )
    target_link_libraries(pyfmi_interop_transport_test PRIVATE pyfmi_interop_runtime)
    pyfmi_interop_link_transport_whole_archive(pyfmi_interop_transport_test)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(pyfmi_interop_transport_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME pyfmi_interop_transport_test COMMAND pyfmi_interop_transport_test)

    add_executable(pyfmi_interop_channel_test
        tests/test_channel.cpp
    )
    target_link_libraries(pyfmi_interop_channel_test PRIVATE pyfmi_interop_runtime)
    pyfmi_interop_link_transport_whole_archive(pyfmi_interop_channel_test)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(pyfmi_interop_channel_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME pyfmi_interop_channel_test COMMAND pyfmi_interop_channel_test)
endif()
