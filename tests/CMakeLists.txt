add_executable(wallet_tests
    main.cpp
    test_barcodeformat.cpp
    test_barcodematrix.cpp
    test_backup.cpp
    test_catima_importer.cpp
    test_gs1.cpp
    test_document.cpp
    test_ean.cpp
    test_upce.cpp
    test_inmemory_repository.cpp
    test_code39.cpp
    test_codabar_itf.cpp
    test_code128.cpp
    test_qr.cpp
    test_cardvalidator.cpp
)
target_include_directories(wallet_tests PRIVATE ${PROJECT_SOURCE_DIR}/third_party/doctest)
target_link_libraries(wallet_tests PRIVATE wallet_core)
add_test(NAME wallet_tests COMMAND wallet_tests)

add_executable(logscrub_tests logscrub/test_logscrub.cpp ${PROJECT_SOURCE_DIR}/app/src/LogScrub.cpp)
add_test(NAME logscrub_tests COMMAND logscrub_tests)
