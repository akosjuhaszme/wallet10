// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    id: aboutPage
    property variant navPane // set by main.qml

    // Single place for the support link (also encoded in the QR code below).
    property string kofiUrl: "https://ko-fi.com/akosjuhaszme"
    property string repoUrl: "https://github.com/akosjuhaszme/wallet10"

    titleBar: TitleBar {
        title: qsTr("About")
    }

    attachedObjects: [
        ComponentDefinition {
            id: feedbackPageDefinition
            source: "asset:///FeedbackPage.qml"
        }
    ]

    function openUrl(url) {
        _cards.openUrl(url);
    }

    ScrollView {
        Container {
            leftPadding: ui.du(3)
            rightPadding: ui.du(3)
            topPadding: ui.du(3)
            bottomPadding: ui.du(3)

            Label {
                text: "Wallet10"
                textStyle.base: SystemDefaults.TextStyles.BigText
                horizontalAlignment: HorizontalAlignment.Center
            }
            Label {
                text: qsTr("Version %1").arg(_cards.appVersion())
                horizontalAlignment: HorizontalAlignment.Center
            }
            Label {
                text: qsTr("Open-source loyalty card wallet for BlackBerry 10. Free software under the MIT licence.")
                multiline: true
                horizontalAlignment: HorizontalAlignment.Center
                textStyle.textAlign: TextAlign.Center
            }
            Button {
                text: qsTr("Send feedback")
                horizontalAlignment: HorizontalAlignment.Center
                onClicked: aboutPage.navPane.push(feedbackPageDefinition.createObject())
            }
            Button {
                text: qsTr("Source code on GitHub")
                horizontalAlignment: HorizontalAlignment.Center
                onClicked: aboutPage.openUrl(aboutPage.repoUrl)
            }

            Divider {}

            Label {
                text: qsTr("Support the project")
                textStyle.base: SystemDefaults.TextStyles.TitleText
                horizontalAlignment: HorizontalAlignment.Center
            }
            Label {
                text: qsTr("If Wallet10 is useful to you, you can support its development on Ko-fi. Scan the code with another phone or open the link.")
                multiline: true
                horizontalAlignment: HorizontalAlignment.Center
                textStyle.textAlign: TextAlign.Center
            }
            Container {
                // White quiet zone so other phones can read the code in dark theme too.
                background: Color.White
                horizontalAlignment: HorizontalAlignment.Center
                topPadding: ui.du(2)
                bottomPadding: ui.du(2)
                leftPadding: ui.du(2)
                rightPadding: ui.du(2)
                ImageView {
                    id: kofiQr
                    scalingMethod: ScalingMethod.None
                    image: _barcodes.image("qr", aboutPage.kofiUrl, 360, 360)
                }
            }
            Label {
                text: aboutPage.kofiUrl.replace("https://", "")
                horizontalAlignment: HorizontalAlignment.Center
            }
            Button {
                text: qsTr("Open Ko-fi")
                horizontalAlignment: HorizontalAlignment.Center
                onClicked: aboutPage.openUrl(aboutPage.kofiUrl)
            }
        }
    }
}
