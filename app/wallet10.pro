#
# Copyright (c) 2013, 2014 BlackBerry Limited.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

APP_NAME = wallet10

CONFIG += qt warn_on cascades10
CONFIG += lrelease
QT += sql
QMAKE_CXXFLAGS += -std=gnu++11
LIBS += -lbbsystem -lbbcascadesmultimedia -lbbcascadespickers -lcamapi

TRANSLATIONS += $$PWD/translations/wallet10_hu.ts

include(config.pri)
include(../core/core.pri)

LIBS += -lbb

SOURCES += \
    $$PWD/src/BarcodeImage.cpp \
    $$PWD/src/DocumentController.cpp \
    $$PWD/src/PhotoImage.cpp \
    $$PWD/src/DocumentStore.cpp \
    $$PWD/src/DocumentBackup.cpp \
    $$PWD/src/PinVault.cpp \
    $$files($$PWD/3rdparty/mbedtls/library/*.c)

HEADERS += \
    $$PWD/src/BarcodeImage.h \
    $$PWD/src/DocumentController.h \
    $$PWD/src/PhotoImage.h \
    $$PWD/src/DocumentStore.h \
    $$PWD/src/DocumentBackup.h \
    $$PWD/src/PinVault.h

# Fetched by .github/scripts/fetch-mbedtls.sh
INCLUDEPATH += $$PWD/3rdparty/mbedtls/include $$PWD/3rdparty/mbedtls/library
