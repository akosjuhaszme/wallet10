# SPDX-License-Identifier: MIT
# CMake build of the BB10 app with the community Docker toolchain
# (ghcr.io/xiazy/blackberry10-toolchain: Clang + Qt 4.8.6 / Cascades, packs unsigned dev .bar).
# Used by CI; Momentics users keep using wallet10.pro. Keep the source lists of both in sync.
cmake_minimum_required(VERSION 3.20)
project(wallet10 LANGUAGES C CXX)

# Same language level as the BB10 NDK (GCC 4.8) so code stays buildable with Momentics.
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/arm/o.le-v7-g")

include(BB10Qt4)

set(WALLET_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
find_program(LRELEASE_EXECUTABLE NAMES lrelease lrelease-qt5 REQUIRED)
set(TRANSLATION_QM "${CMAKE_CURRENT_BINARY_DIR}/translations/wallet10_hu.qm")
add_custom_command(
    OUTPUT "${TRANSLATION_QM}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/translations"
    COMMAND "${LRELEASE_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/translations/wallet10_hu.ts"
            -qm "${TRANSLATION_QM}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/translations/wallet10_hu.ts"
    VERBATIM
)
add_custom_target(wallet10_translations ALL DEPENDS "${TRANSLATION_QM}")

# Mbed TLS (Apache-2.0), fetched by .github/scripts/fetch-mbedtls.sh into 3rdparty/mbedtls (pinned tag).
# Used for the encrypted ID documents (PBKDF2, AES-GCM, random numbers).
set(MBEDTLS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/mbedtls")
if(NOT EXISTS "${MBEDTLS_DIR}/library/gcm.c")
    message(FATAL_ERROR "Mbed TLS missing: run .github/scripts/fetch-mbedtls.sh")
endif()
file(GLOB MBEDTLS_SOURCES "${MBEDTLS_DIR}/library/*.c")
add_library(mbedtls_bundled STATIC ${MBEDTLS_SOURCES})
set_target_properties(mbedtls_bundled PROPERTIES C_EXTENSIONS ON)
target_include_directories(mbedtls_bundled PUBLIC "${MBEDTLS_DIR}/include" PRIVATE "${MBEDTLS_DIR}/library")

file(GLOB WALLET_CORE_SOURCES CONFIGURE_DEPENDS "${WALLET_ROOT}/core/src/*.cpp")

qt4_wrap_cpp(MOC_SOURCES src/applicationui.h src/CardController.h src/DocumentController.h src/BarcodeImage.h src/Feedback.h)

add_executable(wallet10
    src/main.cpp
    src/applicationui.cpp
    src/CardController.cpp
    src/SqlCardRepository.cpp
    src/SqlCardRepository.h
    src/SqlCardRepositoryMapping.h
    src/BarcodeImage.cpp
    src/Feedback.cpp
    src/LogScrub.cpp
    src/DocumentController.cpp
    src/PhotoImage.cpp
    src/DocumentStore.cpp
    src/DocumentBackup.cpp
    src/PinVault.cpp
    ${WALLET_CORE_SOURCES}
    "${WALLET_ROOT}/third_party/qrcodegen/qrcodegen.c"
    ${MOC_SOURCES}
)
add_dependencies(wallet10 wallet10_translations)

target_include_directories(wallet10 PRIVATE
    src
    "${WALLET_ROOT}/core/include"
    "${WALLET_ROOT}/third_party/qrcodegen"
)

target_link_libraries(wallet10 PRIVATE
    bbcascades
    bbcascadesmultimedia
    bbcascadespickers
    camapi
    bbdevice
    bbplatform
    bbsystem
    bb
    QtDeclarative
    QtScript
    QtSvg
    QtSql
    sqlite3
    z
    mbedtls_bundled
    QtXmlPatterns
    QtGui
    QtNetwork
    socket
    QtCore
)
