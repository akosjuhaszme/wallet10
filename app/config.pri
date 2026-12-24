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

BASEDIR = $$quote($$_PRO_FILE_PWD_)

device {
    CONFIG(debug, debug|release) {
        SOURCES += \
            $$quote($$BASEDIR/src/CardController.cpp) \
            $$quote($$BASEDIR/src/applicationui.cpp) \
            $$quote($$BASEDIR/src/SqlCardRepository.cpp) \
            $$quote($$BASEDIR/src/main.cpp)
        HEADERS += \
            $$quote($$BASEDIR/src/CardController.h) \
            $$quote($$BASEDIR/src/QtClock.h) \
            $$quote($$BASEDIR/src/applicationui.h) \
            $$quote($$BASEDIR/src/SqlCardRepository.h) \
            $$quote($$BASEDIR/src/SqlCardRepositoryMapping.h)
    }

    CONFIG(release, debug|release) {
        SOURCES += \
            $$quote($$BASEDIR/src/CardController.cpp) \
            $$quote($$BASEDIR/src/applicationui.cpp) \
            $$quote($$BASEDIR/src/SqlCardRepository.cpp) \
            $$quote($$BASEDIR/src/main.cpp)
        HEADERS += \
            $$quote($$BASEDIR/src/CardController.h) \
            $$quote($$BASEDIR/src/QtClock.h) \
            $$quote($$BASEDIR/src/applicationui.h) \
            $$quote($$BASEDIR/src/SqlCardRepository.h) \
            $$quote($$BASEDIR/src/SqlCardRepositoryMapping.h)
    }
}

simulator {
    CONFIG(debug, debug|release) {
        SOURCES += \
            $$quote($$BASEDIR/src/CardController.cpp) \
            $$quote($$BASEDIR/src/applicationui.cpp) \
            $$quote($$BASEDIR/src/SqlCardRepository.cpp) \
            $$quote($$BASEDIR/src/main.cpp)
        HEADERS += \
            $$quote($$BASEDIR/src/CardController.h) \
            $$quote($$BASEDIR/src/QtClock.h) \
            $$quote($$BASEDIR/src/applicationui.h) \
            $$quote($$BASEDIR/src/SqlCardRepository.h) \
            $$quote($$BASEDIR/src/SqlCardRepositoryMapping.h)
    }
}

OTHER_FILES += \
    $$quote($$BASEDIR/bar-descriptor.xml) \
    $$quote($$BASEDIR/assets/main.qml) \
    $$quote($$BASEDIR/assets/AppCover.qml) \
    $$quote($$BASEDIR/assets/AboutPage.qml) \
    $$quote($$BASEDIR/assets/EditCardPage.qml) \
    $$quote($$BASEDIR/assets/CardPage.qml) \
    $$quote($$BASEDIR/assets/ScanPage.qml) \
    $$quote($$BASEDIR/assets/DocumentsSheet.qml) \
    $$quote($$BASEDIR/assets/UndoBar.qml) \
    $$quote($$BASEDIR/assets/DocumentPage.qml) \
    $$quote($$BASEDIR/assets/EditDocumentPage.qml) \
    $$quote($$BASEDIR/assets/DocumentCameraPage.qml) \
    $$quote($$BASEDIR/assets/DocumentPhotoPage.qml) \
    $$quote($$BASEDIR/assets/DocumentPinPage.qml) \
    $$quote($$BASEDIR/assets/PointsHistoryPage.qml) \
    $$quote($$BASEDIR/assets/1440x1440/icon.png) \
    $$quote($$BASEDIR/assets/720x720/icon.png)

INCLUDEPATH += $$quote($$BASEDIR/src)
