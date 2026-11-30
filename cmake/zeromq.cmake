# ZeroMQ transport backend detection.
#
# `PYFMI_INTEROP_WITH_ZMQ` selects the optional native `zmq` transport:
#   * `AUTO` — enable when libzmq is found, otherwise build without it;
#   * `ON`   — require libzmq and fail configuration when it is missing;
#   * `OFF`  — always build without it.
#
# `ZMQ_ROOT` adds `${ZMQ_ROOT}/include`, `${ZMQ_ROOT}/lib`, and
# `${ZMQ_ROOT}/lib/*-linux-gnu` as search hints (useful for an extracted
# package prefix).  When enabled, exports the interface target
# `pyfmi_interop::zmq`, defines `PYFMI_INTEROP_HAVE_ZMQ`, and sets the cache
# variable `PYFMI_INTEROP_HAVE_ZMQ`.

include_guard(GLOBAL)

if(NOT DEFINED PYFMI_INTEROP_WITH_ZMQ)
    set(
        PYFMI_INTEROP_WITH_ZMQ
        "AUTO"
        CACHE STRING
        "ZeroMQ transport support: AUTO, ON or OFF"
    )
endif()

string(TOUPPER "${PYFMI_INTEROP_WITH_ZMQ}" _pyfmi_zmq_mode)
if(NOT _pyfmi_zmq_mode MATCHES "^(AUTO|ON|OFF)$")
    message(
        FATAL_ERROR
        "PYFMI_INTEROP_WITH_ZMQ='${PYFMI_INTEROP_WITH_ZMQ}' is invalid; use AUTO, ON or OFF"
    )
endif()

set(
    PYFMI_INTEROP_HAVE_ZMQ
    OFF
    CACHE BOOL
    "Whether the ZeroMQ transport backend is enabled"
    FORCE
)

if(_pyfmi_zmq_mode STREQUAL "OFF")
    message(STATUS "pyfmi_interop: ZeroMQ transport disabled (PYFMI_INTEROP_WITH_ZMQ=OFF)")
    return()
endif()

set(_pyfmi_zmq_include_hints "")
set(_pyfmi_zmq_library_hints "")
if(ZMQ_ROOT)
    list(APPEND _pyfmi_zmq_include_hints "${ZMQ_ROOT}/include")
    list(APPEND _pyfmi_zmq_library_hints "${ZMQ_ROOT}/lib")
    file(GLOB _pyfmi_zmq_lib_subdirs "${ZMQ_ROOT}/lib/*-linux-gnu")
    list(APPEND _pyfmi_zmq_library_hints ${_pyfmi_zmq_lib_subdirs})
endif()

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(ZMQ QUIET libzmq)
    if(ZMQ_FOUND)
        list(APPEND _pyfmi_zmq_include_hints ${ZMQ_INCLUDE_DIRS})
        list(APPEND _pyfmi_zmq_library_hints ${ZMQ_LIBRARY_DIRS})
    endif()
endif()

find_path(ZMQ_INCLUDE_DIR zmq.h HINTS ${_pyfmi_zmq_include_hints})
find_library(ZMQ_LIBRARY NAMES zmq HINTS ${_pyfmi_zmq_library_hints})

if(ZMQ_INCLUDE_DIR AND ZMQ_LIBRARY)
    add_library(pyfmi_interop_zmq INTERFACE)
    add_library(pyfmi_interop::zmq ALIAS pyfmi_interop_zmq)
    target_include_directories(pyfmi_interop_zmq INTERFACE "${ZMQ_INCLUDE_DIR}")
    target_link_libraries(pyfmi_interop_zmq INTERFACE "${ZMQ_LIBRARY}")
    target_compile_definitions(pyfmi_interop_zmq INTERFACE PYFMI_INTEROP_HAVE_ZMQ=1)
    set(
        PYFMI_INTEROP_HAVE_ZMQ
        ON
        CACHE BOOL
        "Whether the ZeroMQ transport backend is enabled"
        FORCE
    )
    message(STATUS "pyfmi_interop: ZeroMQ transport enabled (${ZMQ_LIBRARY})")
elseif(_pyfmi_zmq_mode STREQUAL "ON")
    message(
        FATAL_ERROR
        "pyfmi_interop: PYFMI_INTEROP_WITH_ZMQ=ON but libzmq was not found. "
        "Install the libzmq development package, or set ZMQ_ROOT, ZMQ_INCLUDE_DIR, and ZMQ_LIBRARY."
    )
else()
    message(STATUS "pyfmi_interop: ZeroMQ not found; building without the zmq transport")
endif()
