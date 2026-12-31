// SPDX-License-Identifier: MIT
// A document photo full screen, pinch to zoom.
import bb.cascades 1.4
import bb.system 1.2

Page {
    id: photoPage
    property string documentId: ""
    property bool front: true

    onDocumentIdChanged: reload()
    onFrontChanged: reload()

    function reload() {
        if (documentId == "" || !_docs.unlocked)
            return;
        var image = _docs.photo(documentId, front);
        photoView.image = image ? image : null;
        missingLabel.visible = image ? false : true;
    }

    onCreationCompleted: {
        _docs.documentsChanged.connect(photoPage.reload);
    }

    titleBar: TitleBar {
        title: photoPage.front ? qsTr("Front") : qsTr("Back")
    }

    actions: [
        ActionItem {
            title: photoPage.front ? qsTr("Show back") : qsTr("Show front")
            imageSource: "asset:///images/ic_flip.png"
            ActionBar.placement: ActionBarPlacement.OnBar
            onTriggered: photoPage.front = !photoPage.front
        },
        ActionItem {
            title: qsTr("Rotate")
            imageSource: "asset:///images/ic_rotate.png"
            ActionBar.placement: ActionBarPlacement.OnBar
            onTriggered: _docs.rotatePhoto(photoPage.documentId, photoPage.front)
        },
        DeleteActionItem {
            title: qsTr("Delete photo")
            onTriggered: deleteDialog.show()
        }
    ]

    attachedObjects: [
        SystemDialog {
            id: deleteDialog
            title: qsTr("Delete photo?")
            body: qsTr("This cannot be undone.")
            confirmButton.label: qsTr("Delete")
            cancelButton.label: qsTr("Cancel")
            onFinished: {
                if (value == SystemUiResult.ConfirmButtonSelection)
                    _docs.removePhoto(photoPage.documentId, photoPage.front);
            }
        }
    ]

    Container {
        background: Color.Black
        layout: DockLayout {}
        ScrollView {
            horizontalAlignment: HorizontalAlignment.Fill
            verticalAlignment: VerticalAlignment.Fill
            scrollViewProperties.pinchToZoomEnabled: true
            scrollViewProperties.maxContentScale: 5.0
            scrollViewProperties.minContentScale: 1.0
            ImageView {
                id: photoView
                scalingMethod: ScalingMethod.AspectFit
                horizontalAlignment: HorizontalAlignment.Center
                verticalAlignment: VerticalAlignment.Center
            }
        }
        Label {
            id: missingLabel
            visible: false
            text: qsTr("There is no photo of this side.")
            textStyle.color: Color.White
            horizontalAlignment: HorizontalAlignment.Center
            verticalAlignment: VerticalAlignment.Center
        }
    }
}
