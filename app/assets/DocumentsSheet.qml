// SPDX-License-Identifier: MIT
// ID documents, on their own sheet: closing the sheet when the documents lock takes every
// decrypted page off the screen at once.
import bb.cascades 1.4
import bb.system 1.2

Sheet {
    id: sheet
    peekEnabled: false
    property variant cameraPage

    function documentsLocked() {
        if (cameraPage)
            cameraPage.closeCamera();
        sheet.close();
    }

    onCreationCompleted: {
        _docs.locked.connect(sheet.documentsLocked);
    }

    content: NavigationPane {
        id: nav

        onPopTransitionEnded: {
            if (page.closeCamera) {
                page.closeCamera();
                sheet.cameraPage = undefined;
            }
            page.destroy();
        }

        function openDocument(id) {
            var page = documentPageDefinition.createObject();
            page.navPane = nav;
            page.photoRequested.connect(nav.openCamera);
            page.editRequested.connect(nav.openEditor);
            page.deleted.connect(nav.documentDeleted);
            page.documentId = id;
            nav.push(page);
        }

        function openEditor(id) {
            var page = editPageDefinition.createObject();
            page.load(id);
            page.cancelled.connect(nav.closePage);
            page.saved.connect(nav.editorSaved);
            nav.push(page);
        }

        function editorSaved(id, isNew) {
            nav.pop();
            if (isNew)
                nav.openDocument(id);
        }

        function openCamera(id, front) {
            var page = cameraPageDefinition.createObject();
            page.documentId = id;
            page.front = front;
            page.finished.connect(nav.closePage);
            sheet.cameraPage = page;
            nav.push(page);
        }

        function documentDeleted() {
            nav.pop();
            undoBar.dismissed = false;
        }

        function closePage() {
            nav.pop();
        }

        Page {
            id: listPage
            titleBar: TitleBar {
                title: qsTr("Documents")
                dismissAction: ActionItem {
                    title: qsTr("Close")
                    onTriggered: sheet.close()
                }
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
                                nav.openDocument(data.id);
                        }
                    }
                    Label {
                        id: emptyLabel
                        visible: false
                        text: qsTr("No documents yet. Tap \"Add document\" to add your first one.")
                        multiline: true
                        textStyle.textAlign: TextAlign.Center
                        horizontalAlignment: HorizontalAlignment.Center
                        verticalAlignment: VerticalAlignment.Center
                    }
                }
                UndoBar {
                    id: undoBar
                    name: _docs.removedTitle
                    onUndo: _docs.undoRemove()
                }
            }

            actions: [
                ActionItem {
                    title: qsTr("Add document")
                    enabled: _docs.unlocked
                    imageSource: "asset:///images/ic_add.png"
                    ActionBar.placement: ActionBarPlacement.Signature
                    onTriggered: nav.openEditor("")
                },
                ActionItem {
                    title: qsTr("Undo delete")
                    enabled: _docs.removedTitle != ""
                    ActionBar.placement: ActionBarPlacement.InOverflow
                    onTriggered: _docs.undoRemove()
                },
                ActionItem {
                    title: qsTr("Lock now")
                    enabled: _docs.unlocked
                    ActionBar.placement: ActionBarPlacement.InOverflow
                    onTriggered: _docs.lock()
                },
                ActionItem {
                    title: qsTr("PIN and locking")
                    enabled: _docs.unlocked
                    ActionBar.placement: ActionBarPlacement.InOverflow
                    onTriggered: nav.push(pinPageDefinition.createObject())
                }
            ]
        }
    }

    attachedObjects: [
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
