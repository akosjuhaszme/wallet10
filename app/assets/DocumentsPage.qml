// SPDX-License-Identifier: MIT
// ID documents: PIN entry and the list. A normal page (not a sheet), because the app menu
// cannot be opened over a sheet. main.qml closes it with every page above it on locking.
import bb.cascades 1.4
import bb.system 1.2

Page {
    id: listPage
    property variant navPane
    property bool isDocumentsPage: true   // main.qml tells this page from the others by it
    property string openAfterPop: ""      // new document to show once the editor has gone

    // Called by main.qml when a page above this one has finished closing.
    function pagePopped() {
        if (openAfterPop == "")
            return;
        var id = openAfterPop;
        openAfterPop = "";
        openDocument(id);
    }

    function openDocument(id) {
        var page = documentPageDefinition.createObject();
        page.navPane = navPane;
        page.photoRequested.connect(listPage.openCamera);
        page.editRequested.connect(listPage.openEditor);
        page.deleted.connect(listPage.documentDeleted);
        page.documentId = id;
        navPane.push(page);
    }

    function openEditor(id) {
        var page = editPageDefinition.createObject();
        page.load(id);
        page.cancelled.connect(listPage.closePage);
        page.saved.connect(listPage.editorSaved);
        navPane.push(page);
    }

    function editorSaved(id, isNew) {
        // A push while the pop is still running can get lost, so the new document waits.
        if (isNew)
            openAfterPop = id;
        savedToast.show();
        navPane.pop();
    }

    function openCamera(id, front) {
        var page = cameraPageDefinition.createObject();
        page.documentId = id;
        page.front = front;
        page.finished.connect(listPage.closePage);
        navPane.push(page);
    }

    function documentDeleted() {
        undoBar.offered = true;
        navPane.pop();
    }

    function undoDelete() {
        var title = _docs.removedTitle;
        if (!_docs.unlocked)
            undoToast.body = qsTr("Unlock the documents first.");
        else if (title == "")
            undoToast.body = qsTr("There is no deleted document to bring back.");
        else if (_docs.undoRemove())
            undoToast.body = qsTr("\"%1\" restored").arg(title);
        else
            undoToast.body = qsTr("The document could not be restored.");
        undoToast.show();
    }

    function closePage() {
        navPane.pop();
    }

    titleBar: TitleBar {
        title: qsTr("Documents")
    }

    function reload() {
        documentModel.clear();
        if (_docs.unlocked)
            documentModel.append(_docs.documents());
        emptyLabel.visible = _docs.unlocked && documentModel.isEmpty();
    }

    function pinDone(error) {
        pinMessage.text = error;
        if (error == "")
            listPage.reload();
        else if (!_docs.unlocked)
            pinField.requestFocus();
    }

    function submitPin() {
        var error = _docs.hasVault ? _docs.unlock(pinField.text)
                                   : _docs.createPin(pinField.text, repeatField.text);
        pinMessage.text = error;
        // Keep a new PIN that was refused so it can be corrected.
        if (error == "" || _docs.hasVault) {
            pinField.text = "";
            repeatField.text = "";
        }
    }

    onCreationCompleted: {
        _docs.documentsChanged.connect(listPage.reload);
        _docs.pinFinished.connect(listPage.pinDone);
        reload();
    }

    Container {
        Container {
            layout: DockLayout {}
            layoutProperties: StackLayoutProperties { spaceQuota: 1 }
            horizontalAlignment: HorizontalAlignment.Fill

            // PIN entry, or choosing a PIN the first time.
            ScrollView {
                visible: !_docs.unlocked
                horizontalAlignment: HorizontalAlignment.Fill
                Container {
                    leftPadding: ui.du(3)
                    rightPadding: ui.du(3)
                    topPadding: ui.du(3)
                    bottomPadding: ui.du(3)

                    Label {
                        text: _docs.hasVault ? qsTr("Enter your PIN") : qsTr("Choose a PIN")
                        textStyle.base: SystemDefaults.TextStyles.TitleText
                    }
                    Label {
                        visible: !_docs.hasVault
                        multiline: true
                        text: qsTr("Your documents are encrypted with this PIN. Use at least 6 characters; letters are allowed and make it much stronger. A forgotten PIN cannot be recovered.")
                    }
                    TextField {
                        id: pinField
                        enabled: !_docs.busy
                        hintText: qsTr("PIN")
                        inputMode: TextFieldInputMode.Password
                        input.submitKey: _docs.hasVault ? SubmitKey.Go : SubmitKey.Next
                        input.onSubmitted: {
                            if (_docs.hasVault)
                                listPage.submitPin();
                            else
                                repeatField.requestFocus();
                        }
                    }
                    TextField {
                        id: repeatField
                        visible: !_docs.hasVault
                        enabled: !_docs.busy
                        hintText: qsTr("Repeat the PIN")
                        inputMode: TextFieldInputMode.Password
                        input.submitKey: SubmitKey.Go
                        input.onSubmitted: listPage.submitPin()
                    }
                    Label {
                        id: pinMessage
                        visible: text != ""
                        multiline: true
                        textStyle.color: Color.Red
                    }
                    Button {
                        text: _docs.hasVault ? qsTr("Unlock") : qsTr("Set PIN")
                        enabled: !_docs.busy
                        horizontalAlignment: HorizontalAlignment.Center
                        onClicked: listPage.submitPin()
                    }
                    ActivityIndicator {
                        running: _docs.busy
                        preferredWidth: ui.du(8)
                        preferredHeight: ui.du(8)
                        horizontalAlignment: HorizontalAlignment.Center
                    }
                    Button {
                        visible: _docs.hasVault
                        enabled: !_docs.busy
                        text: qsTr("Forgot the PIN?")
                        horizontalAlignment: HorizontalAlignment.Center
                        onClicked: resetDialog.show()
                    }
                    Label {
                        multiline: true
                        text: qsTr("These are copies for your own reference. They do not replace the original documents.")
                        textStyle.base: SystemDefaults.TextStyles.SmallText
                    }
                }
            }

            ListView {
                id: documentList
                visible: _docs.unlocked
                dataModel: ArrayDataModel {
                    id: documentModel
                }
                listItemComponents: [
                    ListItemComponent {
                        type: ""
                        StandardListItem {
                            title: ListItemData.title
                            description: ListItemData.expiryText != "" ? ListItemData.expiryText : ListItemData.typeLabel
                            status: ListItemData.expiryState == "passed" || ListItemData.expiryState == "soon" ? "!" : ""
                        }
                    }
                ]
                onTriggered: {
                    var data = dataModel.data(indexPath);
                    if (data)
                        listPage.openDocument(data.id);
                }
            }
            Label {
                id: emptyLabel
                visible: false
                text: qsTr("No documents yet. Tap \"Add document\" to add your first one, or restore a backup from the menu (Encrypted backup).")
                multiline: true
                textStyle.textAlign: TextAlign.Center
                horizontalAlignment: HorizontalAlignment.Center
                verticalAlignment: VerticalAlignment.Center
            }
        }
        UndoBar {
            id: undoBar
            name: _docs.removedTitle
            onUndo: listPage.undoDelete()
        }
    }

    shortcuts: [
        Shortcut { key: "c"; onTriggered: if (_docs.unlocked) listPage.openEditor("") },
        Shortcut { key: "l"; onTriggered: if (_docs.unlocked) _docs.lock() }
    ]

    actions: [
        ActionItem {
            title: qsTr("Add document")
            enabled: _docs.unlocked
            imageSource: "asset:///images/ic_add.png"
            ActionBar.placement: ActionBarPlacement.Signature
            onTriggered: listPage.openEditor("")
        },
        ActionItem {
            // Always enabled: on the phone the menu kept showing it grey after a delete.
            title: qsTr("Undo delete")
            imageSource: "asset:///images/ic_undo.png"
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: listPage.undoDelete()
        },
        ActionItem {
            title: qsTr("Lock now")
            imageSource: "asset:///images/ic_lock.png"
            enabled: _docs.unlocked
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: _docs.lock()
        },
        ActionItem {
            title: qsTr("PIN and locking")
            imageSource: "asset:///images/ic_lock.png"
            enabled: _docs.unlocked
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: listPage.navPane.push(pinPageDefinition.createObject())
        },
        ActionItem {
            title: qsTr("Encrypted backup")
            imageSource: "asset:///images/ic_export.png"
            enabled: _docs.unlocked
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: listPage.navPane.push(backupPageDefinition.createObject())
        }
    ]

    attachedObjects: [
        SystemToast {
            id: savedToast
            body: qsTr("Document saved")
        },
        SystemToast {
            id: undoToast
        },
        ComponentDefinition {
            id: documentPageDefinition
            source: "asset:///DocumentPage.qml"
        },
        ComponentDefinition {
            id: editPageDefinition
            source: "asset:///EditDocumentPage.qml"
        },
        ComponentDefinition {
            id: cameraPageDefinition
            source: "asset:///DocumentCameraPage.qml"
        },
        ComponentDefinition {
            id: pinPageDefinition
            source: "asset:///DocumentPinPage.qml"
        },
        ComponentDefinition {
            id: backupPageDefinition
            source: "asset:///DocumentBackupPage.qml"
        },
        SystemDialog {
            id: resetDialog
            title: qsTr("Delete all documents?")
            body: qsTr("The PIN cannot be recovered. You can only delete every stored document and start again with a new PIN. Your loyalty cards are not affected.")
            confirmButton.label: qsTr("Delete all")
            cancelButton.label: qsTr("Cancel")
            onFinished: {
                if (value == SystemUiResult.ConfirmButtonSelection) {
                    pinMessage.text = _docs.resetAll() ? "" : qsTr("The documents could not be deleted.");
                }
            }
        }
    ]
}
