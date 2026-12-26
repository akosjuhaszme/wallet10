/* Copyright (c) 2012, 2013 BlackBerry Limited.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
// Adapted for Wallet10 from blackberry/Cascades-Samples barcodereader (Apache-2.0).
// Scans a card's barcode with the rear camera and reports number + format key.
import bb.cascades 1.4
import bb.cascades.multimedia 1.0

Page {
    id: scanPage
    // number, format key as used by _cards ("ean13", "code128", ...)
    signal scanned(string number, string format)
    property bool done: false
    property bool cameraOn: false

    titleBar: TitleBar {
        title: qsTr("Scan barcode")
    }

    function formatKey(detected) {
        if (detected == BarcodeFormat.Ean13)   return "ean13";
        if (detected == BarcodeFormat.Ean8)    return "ean8";
        if (detected == BarcodeFormat.UpcA)    return "upca";
        if (detected == BarcodeFormat.UpcE)    return "upce";
        if (detected == BarcodeFormat.Code128) return "code128";
        if (detected == BarcodeFormat.Code39)  return "code39";
        if (detected == BarcodeFormat.Codabar) return "codabar";
        if (detected == BarcodeFormat.Itf)     return "itf";
        if (detected == BarcodeFormat.QrCode)  return "qr";
        return "";
    }

    Container {
        background: Color.Black
        layout: DockLayout {}

        Camera {
            id: camera
            horizontalAlignment: HorizontalAlignment.Fill
            verticalAlignment: VerticalAlignment.Fill

            onCameraOpened: {
                if (!scanPage.cameraOn) { // paused while it was still opening
                    camera.close();
                    return;
                }
                getSettings(cameraSettings);
                cameraSettings.focusMode = CameraFocusMode.ContinuousAuto;
                cameraSettings.shootingMode = CameraShootingMode.Stabilization;
                applySettings(cameraSettings);
                camera.startViewfinder();
            }
            onCameraOpenFailed: {
                hintLabel.text = qsTr("The camera could not be opened.");
            }

            attachedObjects: [
                BarcodeDetector {
                    id: barcodeDetector
                    camera: camera
                    formats: BarcodeFormat.Any
                    onDetected: {
                        if (scanPage.done)
                            return;
                        var key = scanPage.formatKey(format);
                        if (key == "") {
                            hintLabel.text = qsTr("This barcode type is not supported yet. You can type the number instead.");
                            return;
                        }
                        scanPage.done = true;
                        scanPage.pauseCamera();
                        scanPage.scanned(data, key);
                    }
                },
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
                text: qsTr("Point the camera at the card's barcode.")
                textStyle.color: Color.White
                textStyle.textAlign: TextAlign.Center
            }
        }
    }

    onCreationCompleted: {
        resumeCamera();
    }

    function pauseCamera() {
        if (!cameraOn)
            return;
        cameraOn = false;
        camera.stopViewfinder();
        camera.close();
    }

    function resumeCamera() {
        if (cameraOn || done)
            return;
        cameraOn = true;
        camera.open(CameraUnit.Rear);
    }

    function closeCamera() {
        done = true;
        pauseCamera();
    }
}
