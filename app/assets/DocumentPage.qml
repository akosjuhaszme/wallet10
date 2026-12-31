// SPDX-License-Identifier: MIT
// One ID document: photos and fields. Pictures are decrypted into memory only.
import bb.cascades 1.4
import bb.cascades.pickers 1.0
import bb.system 1.2

Page {
    id: documentPage
    property variant navPane
    property string documentId: ""
    property variant doc: ({})
    signal photoRequested(string id, bool front)
    signal editRequested(string id)
    signal deleted()

    onDocumentIdChanged: reload()

    function reload() {
        if (documentId == "" || !_docs.unlocked)
            return;
        var found = _docs.document(documentId);
        if (!found.id)
            return;
        doc = found;
        frontView.image = found.hasFront ? _docs.photo(documentId, true) : null;
        backView.image = found.hasBack ? _docs.photo(documentId, false) : null;
    }

    function photoTapped(front) {
        if (front ? doc.hasFront : doc.hasBack) {
            var page = photoPageDefinition.createObject();
            page.documentId = documentId;
            page.front = front;
            navPane.push(page);
        } else {
            sourceDialog.front = front;
            sourceDialog.show();
        }
    }

    function changePhoto(front) {
        sourceDialog.front = front;
        sourceDialog.show();
    }

    function tell(text) {
        toast.body = text;
        toast.show();
    }

    onCreationCompleted: {
        _docs.documentsChanged.connect(documentPage.reload);
        _docs.calendarFailed.connect(documentPage.tell);
    }

    titleBar: TitleBar {
        title: doc.title ? doc.title : ""
    }

    shortcuts: [
        Shortcut { key: "e"; onTriggered: documentPage.editRequested(documentPage.documentId) }
    ]

    actions: [
        ActionItem {
            title: qsTr("Edit")
            imageSource: "asset:///images/ic_edit.png"
            ActionBar.placement: ActionBarPlacement.OnBar
            onTriggered: documentPage.editRequested(documentPage.documentId)
        },
        ActionItem {
            title: qsTr("Change front photo")
            imageSource: "asset:///images/ic_camera.png"
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: documentPage.changePhoto(true)
        },
        ActionItem {
            title: qsTr("Change back photo")
            imageSource: "asset:///images/ic_camera.png"
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: documentPage.changePhoto(false)
        },
        ActionItem {
            title: qsTr("Remind me in Calendar")
            imageSource: "asset:///images/ic_calendar.png"
            ActionBar.placement: ActionBarPlacement.InOverflow
            enabled: documentPage.doc.expiryState == "ok" || documentPage.doc.expiryState == "soon"
            onTriggered: {
                calendarDialog.body = qsTr("The phone's Calendar opens with an event on %1. It holds only this document's title and expiry date, but the Calendar is not encrypted and may sync to your accounts.").arg(_docs.reminderDay(documentPage.documentId));
                calendarDialog.show();
            }
        },
        DeleteActionItem {
            title: qsTr("Delete")
            onTriggered: deleteDialog.show()
        }
    ]

    attachedObjects: [
        ComponentDefinition {
            id: photoPageDefinition
            source: "asset:///DocumentPhotoPage.qml"
        },
        SystemDialog {
            id: sourceDialog
            property bool front: true
            title: front ? qsTr("Front photo") : qsTr("Back photo")
            body: qsTr("A photo taken here goes straight into the encrypted storage. A picture chosen from the gallery also stays in the gallery, unencrypted.")
            confirmButton.label: qsTr("Take photo")
            customButton.label: qsTr("Gallery")
            cancelButton.label: qsTr("Cancel")
            onFinished: {
                if (value == SystemUiResult.ConfirmButtonSelection)
                    documentPage.photoRequested(documentPage.documentId, front);
                else if (value == SystemUiResult.CustomButtonSelection)
                    photoPicker.open();
            }
        },
        FilePicker {
            id: photoPicker
            type: FileType.Picture
            title: qsTr("Choose a photo")
            onFileSelected: {
                if (selectedFiles.length == 0)
                    return;
                var error = _docs.importPhoto(documentPage.documentId, sourceDialog.front, selectedFiles[0], false);
                toast.body = error != "" ? error
                    : qsTr("Encrypted copy saved. The original is still in your gallery; delete it there if you do not need it.");
                toast.show();
            }
        },
        SystemDialog {
            id: calendarDialog
            title: qsTr("Remind me in Calendar")
            confirmButton.label: qsTr("Continue")
            cancelButton.label: qsTr("Cancel")
            onFinished: {
                if (value != SystemUiResult.ConfirmButtonSelection)
                    return;
                var error = _docs.remindInCalendar(documentPage.documentId);
                if (error != "")
                    documentPage.tell(error);
            }
        },
        SystemDialog {
            id: deleteDialog
            title: qsTr("Delete document?")
            body: qsTr("You can undo this for 24 hours, until you delete another document. After that the document and its photos are gone for good.")
            confirmButton.label: qsTr("Delete")
            cancelButton.label: qsTr("Cancel")
            onFinished: {
                if (value != SystemUiResult.ConfirmButtonSelection)
                    return;
                if (_docs.remove(documentPage.documentId)) {
                    documentPage.deleted();
                } else {
                    toast.body = qsTr("The document could not be deleted.");
                    toast.show();
                }
            }
        },
        SystemToast { id: toast }
    ]

    ScrollView {
        Container {
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            topPadding: ui.du(2)
            bottomPadding: ui.du(2)

            Container {
                layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
                horizontalAlignment: HorizontalAlignment.Fill
                Container {
                    layout: DockLayout {}
                    layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                    rightMargin: ui.du(2)
                    preferredHeight: ui.du(30)
                    background: Color.create("#22808080")
                    gestureHandlers: [ TapHandler { onTapped: documentPage.photoTapped(true) } ]
                    Label {
                        visible: !documentPage.doc.hasFront
                        text: qsTr("Add front photo")
                        multiline: true
                        textStyle.textAlign: TextAlign.Center
                        horizontalAlignment: HorizontalAlignment.Center
                        verticalAlignment: VerticalAlignment.Center
                    }
                    ImageView {
                        id: frontView
                        scalingMethod: ScalingMethod.AspectFit
                        horizontalAlignment: HorizontalAlignment.Fill
                        verticalAlignment: VerticalAlignment.Fill
                    }
                }
                Container {
                    layout: DockLayout {}
                    layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                    preferredHeight: ui.du(30)
                    background: Color.create("#22808080")
                    gestureHandlers: [ TapHandler { onTapped: documentPage.photoTapped(false) } ]
                    Label {
                        visible: !documentPage.doc.hasBack
                        text: qsTr("Add back photo")
                        multiline: true
                        textStyle.textAlign: TextAlign.Center
                        horizontalAlignment: HorizontalAlignment.Center
                        verticalAlignment: VerticalAlignment.Center
                    }
                    ImageView {
                        id: backView
                        scalingMethod: ScalingMethod.AspectFit
                        horizontalAlignment: HorizontalAlignment.Fill
                        verticalAlignment: VerticalAlignment.Fill
                    }
                }
            }

            Label {
                visible: text != ""
                text: documentPage.doc.expiryText ? documentPage.doc.expiryText : ""
                textStyle.base: SystemDefaults.TextStyles.TitleText
                textStyle.color: documentPage.doc.expiryState == "passed" ? Color.Red
                    : (documentPage.doc.expiryState == "soon" ? Color.create("#fb8c00") : Color.Gray)
            }

            Header { title: qsTr("Document number") ; visible: documentPage.doc.number ? true : false }
            Label {
                visible: documentPage.doc.number ? true : false
                text: documentPage.doc.number ? documentPage.doc.number : ""
                textStyle.base: SystemDefaults.TextStyles.BigText
            }
            Header { title: qsTr("Name on the document") ; visible: documentPage.doc.holder ? true : false }
            Label {
                visible: documentPage.doc.holder ? true : false
                text: documentPage.doc.holder ? documentPage.doc.holder : ""
            }
            Header { title: qsTr("Type and issuer") }
            Label {
                multiline: true
                text: (documentPage.doc.typeLabel ? documentPage.doc.typeLabel : "")
                    + (documentPage.doc.issuer ? ", " + documentPage.doc.issuer : "")
            }
            Header { title: qsTr("Notes") ; visible: documentPage.doc.notes ? true : false }
            Label {
                visible: documentPage.doc.notes ? true : false
                text: documentPage.doc.notes ? documentPage.doc.notes : ""
                multiline: true
            }
        }
    }
}
