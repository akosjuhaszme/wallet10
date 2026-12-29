// SPDX-License-Identifier: MIT
// Encrypted backup of the ID documents: save, share, restore.
import bb.cascades 1.4
import bb.cascades.pickers 1.0

Page {
    id: backupPage
    property string savedPath: ""    // written on this page, can be shared
    property string restorePath: ""

    titleBar: TitleBar {
        title: qsTr("Encrypted backup")
    }

    function fileName(path) {
        return path.substring(path.lastIndexOf("/") + 1);
    }

    function save() {
        restoreMessage.text = "";
        saveMessage.text = _docs.saveBackup(passwordField.text, repeatField.text);
    }

    function restore() {
        saveMessage.text = "";
        restoreMessage.text = _docs.restoreBackup(restorePath, restoreField.text);
    }

    function finished(ok, message, path) {
        if (path != "") {
            savedPath = path;
            restorePath = path;
            message = message + "\n" + qsTr("File: Documents/Wallet10/%1").arg(fileName(path));
        }
        if (backupPage.restoring)
            restoreMessage.text = message;
        else
            saveMessage.text = message;
        // Keep the passwords after an error so they can be corrected.
        if (ok) {
            passwordField.text = "";
            repeatField.text = "";
            restoreField.text = "";
        }
    }
    property bool restoring: false

    onCreationCompleted: {
        _docs.backupFinished.connect(backupPage.finished);
        restorePath = _docs.newestBackup();
    }

    ScrollView {
        Container {
            leftPadding: ui.du(3)
            rightPadding: ui.du(3)
            topPadding: ui.du(3)
            bottomPadding: ui.du(3)

            Label {
                multiline: true
                text: qsTr("Saves every document with its photos to one encrypted file in Documents/Wallet10. The file has a password of its own, not your PIN. Without the password nobody can open it, not even you. Copy the file off the phone, or it is lost with the phone.")
            }
            Header {
                title: qsTr("Save")
                topMargin: ui.du(3)
            }
            TextField {
                id: passwordField
                enabled: !_docs.busy
                hintText: qsTr("New password (at least 10 characters)")
                inputMode: TextFieldInputMode.Password
                input.submitKey: SubmitKey.Next
                input.onSubmitted: repeatField.requestFocus()
            }
            TextField {
                id: repeatField
                enabled: !_docs.busy
                hintText: qsTr("Repeat the password")
                inputMode: TextFieldInputMode.Password
                input.submitKey: SubmitKey.Go
                input.onSubmitted: {
                    backupPage.restoring = false;
                    backupPage.save();
                }
            }
            Button {
                text: qsTr("Save backup")
                enabled: !_docs.busy
                horizontalAlignment: HorizontalAlignment.Center
                onClicked: {
                    backupPage.restoring = false;
                    backupPage.save();
                }
            }
            Label {
                id: saveMessage
                visible: text != ""
                multiline: true
            }
            Button {
                visible: backupPage.savedPath != ""
                text: qsTr("Share the file")
                horizontalAlignment: HorizontalAlignment.Center
                onClicked: _docs.shareBackup(backupPage.savedPath)
            }
            ActivityIndicator {
                running: _docs.busy
                preferredWidth: ui.du(8)
                preferredHeight: ui.du(8)
                horizontalAlignment: HorizontalAlignment.Center
            }

            Header {
                title: qsTr("Restore")
                topMargin: ui.du(3)
            }
            Label {
                multiline: true
                text: qsTr("Adds the documents that are missing here. Documents you already have are not changed.")
            }
            Label {
                multiline: true
                text: backupPage.restorePath == "" ? qsTr("No backup found in Documents/Wallet10.")
                                                   : qsTr("File: %1").arg(backupPage.fileName(backupPage.restorePath))
            }
            Button {
                text: qsTr("Choose another file")
                enabled: !_docs.busy
                horizontalAlignment: HorizontalAlignment.Center
                onClicked: filePicker.open()
            }
            TextField {
                id: restoreField
                enabled: !_docs.busy
                hintText: qsTr("Password of the backup")
                inputMode: TextFieldInputMode.Password
                input.submitKey: SubmitKey.Go
                input.onSubmitted: {
                    backupPage.restoring = true;
                    backupPage.restore();
                }
            }
            Button {
                text: qsTr("Restore")
                enabled: !_docs.busy
                horizontalAlignment: HorizontalAlignment.Center
                onClicked: {
                    backupPage.restoring = true;
                    backupPage.restore();
                }
            }
            Label {
                id: restoreMessage
                visible: text != ""
                multiline: true
            }
        }
    }

    attachedObjects: [
        FilePicker {
            id: filePicker
            title: qsTr("Wallet10 document backup (.w10d)")
            type: FileType.Other
            mode: FilePickerMode.Picker
            filter: ["*.w10d"]
            onFileSelected: {
                if (selectedFiles.length > 0)
                    backupPage.restorePath = selectedFiles[0];
            }
        }
    ]
}
