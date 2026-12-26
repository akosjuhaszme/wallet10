// SPDX-License-Identifier: MIT
// Photographs a document. The camera saves into the app's private folder (not the gallery);
// the picture is encrypted at once and the plain file removed.
import bb.cascades 1.4
import bb.cascades.multimedia 1.0

Page {
    id: cameraPage
    property string documentId: ""
    property bool front: true
    property bool ready: false
    property bool closed: false
    property bool cameraOn: false
    signal finished()

    titleBar: TitleBar {
        title: cameraPage.front ? qsTr("Front photo") : qsTr("Back photo")
    }

    actions: [
        ActionItem {
            title: qsTr("Take photo")
            enabled: cameraPage.ready
            imageSource: "asset:///images/ic_scan.png"
            ActionBar.placement: ActionBarPlacement.Signature
            onTriggered: cameraPage.shoot()
        }
    ]

    function shoot() {
        if (!ready)
            return;
        ready = false;
        hintLabel.text = qsTr("Encrypting the photo...");
        camera.capturePhoto();
    }

    function failed(message) {
        hintLabel.text = message;
        ready = true;
    }

    function closeCamera() {
        if (closed)
            return;
        closed = true;
        pauseCamera();
    }

    function pauseCamera() {
        if (!cameraOn)
            return;
        cameraOn = false;
        ready = false;
        camera.stopViewfinder();
        camera.close();
    }

    function resumeCamera() {
        if (cameraOn || closed)
            return;
        cameraOn = true;
        hintLabel.text = qsTr("Fill the picture with the document, then tap to take the photo.");
        camera.open(CameraUnit.Rear);
    }

    Container {
        background: Color.Black
        layout: DockLayout {}

        Camera {
            id: camera
            horizontalAlignment: HorizontalAlignment.Fill
            verticalAlignment: VerticalAlignment.Fill
            gestureHandlers: [ TapHandler { onTapped: cameraPage.shoot() } ]

            onCameraOpened: {
                if (!cameraPage.cameraOn) { // paused while it was still opening
                    camera.close();
                    return;
                }
                getSettings(cameraSettings);
                cameraSettings.focusMode = CameraFocusMode.ContinuousAuto;
                cameraSettings.shootingMode = CameraShootingMode.Stabilization;
                cameraSettings.cameraRollPath = _docs.captureFolder();
                // Without the private folder the picture would land in the gallery: do not shoot then.
                if (applySettings(cameraSettings))
                    camera.startViewfinder();
                else
                    hintLabel.text = qsTr("The camera cannot save privately on this phone. Use a picture from the gallery instead.");
            }
            onViewfinderStarted: cameraPage.ready = cameraPage.cameraOn
            onCameraOpenFailed: hintLabel.text = qsTr("The camera could not be opened.")
            onPhotoCaptureFailed: cameraPage.failed(qsTr("The photo could not be taken. Try again."))
            onPhotoSaveFailed: cameraPage.failed(qsTr("The photo could not be saved. Use a picture from the gallery instead."))
            onPhotoSaved: {
                var error = _docs.importPhoto(cameraPage.documentId, cameraPage.front, fileName, true);
                if (error == "")
                    cameraPage.finished();
                else
                    cameraPage.failed(error);
            }
            attachedObjects: [
                CameraSettings {
                    id: cameraSettings
                }
            ]
        }

        Container {
            horizontalAlignment: HorizontalAlignment.Fill
            verticalAlignment: VerticalAlignment.Bottom
            background: Color.create("#99000000")
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            topPadding: ui.du(2)
            bottomPadding: ui.du(2)
            Label {
                id: hintLabel
                horizontalAlignment: HorizontalAlignment.Center
                multiline: true
                text: qsTr("Fill the picture with the document, then tap to take the photo.")
                textStyle.color: Color.White
                textStyle.textAlign: TextAlign.Center
            }
        }
    }

    onCreationCompleted: {
        resumeCamera();
    }
}
