add_library(wallet_core STATIC
    src/Backup.cpp
    src/BarcodeFormat.cpp
    src/CardValidator.cpp
    src/CatimaImporter.cpp
    src/Gs1.cpp
    src/Document.cpp
    src/EanEncoder.cpp
    src/InMemoryCardRepository.cpp
    src/Code39Encoder.cpp
    src/CodabarEncoder.cpp
    src/ItfEncoder.cpp
    src/Code128Encoder.cpp
    src/QrEncoder.cpp
    ../third_party/qrcodegen/qrcodegen.c
)
target_include_directories(wallet_core PUBLIC include PRIVATE ../third_party/qrcodegen)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(wallet_core PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>"
        "$<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>"
    )
endif()
