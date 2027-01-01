// SPDX-License-Identifier: MIT
import bb.cascades 1.4

// What the app is, how to use it, and what changed (Changelog.qml).
Page {
    id: aboutPage
    property variant navPane // set by main.qml
    titleBar: TitleBar {
        title: qsTr("About")
    }
    attachedObjects: [
        ComponentDefinition {
            id: feedbackPageDefinition
            source: "asset:///FeedbackPage.qml"
        },
        Invocation {
            id: kofiInvoke
            query: InvokeQuery {
                uri: "https://ko-fi.com/akosjuhaszme"
                invokeTargetId: "sys.browser"
            }
        },
        Invocation {
            id: repoInvoke
            query: InvokeQuery {
                uri: "https://github.com/akosjuhaszme/wallet10"
                invokeTargetId: "sys.browser"
            }
        }
    ]
    Container {
        Container {
            horizontalAlignment: HorizontalAlignment.Fill
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            topPadding: ui.du(1)
            bottomPadding: ui.du(1)
            SegmentedControl {
                id: tabs
                horizontalAlignment: HorizontalAlignment.Fill
                Option {
                    text: qsTr("About")
                    selected: true
                }
                Option {
                    text: qsTr("Help")
                }
                Option {
                    text: qsTr("Changelog")
                }
                onSelectedIndexChanged: scroller.scrollToPoint(0, 0, ScrollAnimation.None)
            }
        }
        ScrollView {
            id: scroller
            horizontalAlignment: HorizontalAlignment.Fill
            layoutProperties: StackLayoutProperties {
                spaceQuota: 1
            }
            Container {
                horizontalAlignment: HorizontalAlignment.Fill
                bottomPadding: ui.du(3)

                // About
                Container {
                    visible: tabs.selectedIndex == 0
                    horizontalAlignment: HorizontalAlignment.Fill
                    Container {
                        horizontalAlignment: HorizontalAlignment.Fill
                        leftPadding: ui.du(2)
                        rightPadding: ui.du(2)
                        topPadding: ui.du(2)
                        bottomPadding: ui.du(2)
                        ImageView {
                            imageSource: "asset:///app_icon.png"
                            horizontalAlignment: HorizontalAlignment.Center
                            scalingMethod: ScalingMethod.AspectFit
                            preferredWidth: ui.du(11)
                            preferredHeight: ui.du(11)
                        }
                        Label {
                            text: "Wallet10"
                            textStyle.base: SystemDefaults.TextStyles.BigText
                            horizontalAlignment: HorizontalAlignment.Center
                        }
                        Label {
                            text: qsTr("Version %1").arg(_feedback.version)
                            horizontalAlignment: HorizontalAlignment.Center
                        }
                        Label {
                            text: qsTr("Loyalty cards and ID documents on BlackBerry 10")
                            multiline: true
                            horizontalAlignment: HorizontalAlignment.Center
                            textStyle.base: SystemDefaults.TextStyles.SubtitleText
                            textStyle.textAlign: TextAlign.Center
                        }
                    }
                    InfoSection {
                        title: qsTr("About")
                        text: qsTr("Keep every loyalty card on the phone and show its barcode at the till. ID documents are kept encrypted, behind a PIN.")
                    }
                    InfoSection {
                        title: qsTr("Your data")
                        text: qsTr("Everything stays on the phone. Card photos and numbers leave it only in the backup files you make.")
                    }
                    InfoSection {
                        title: qsTr("Licence")
                        text: qsTr("Free software under the MIT licence. Uses Mbed TLS (Apache-2.0). Not related to the BlackBerry Wallet app. Program names and logos belong to their owners.")
                    }
                    Container {
                        horizontalAlignment: HorizontalAlignment.Fill
                        leftPadding: ui.du(2)
                        rightPadding: ui.du(2)
                        bottomPadding: ui.du(2)
                        Button {
                            text: qsTr("Bug report / feedback")
                            horizontalAlignment: HorizontalAlignment.Fill
                            onClicked: aboutPage.navPane.push(feedbackPageDefinition.createObject())
                        }
                        Button {
                            text: qsTr("Source code on GitHub")
                            horizontalAlignment: HorizontalAlignment.Fill
                            onClicked: repoInvoke.trigger("bb.action.OPEN")
                        }
                    }
                    InfoSection {
                        title: qsTr("Support the project")
                        text: qsTr("If Wallet10 is useful to you, you can support its development on Ko-fi. Scan the code with another phone or open the link.")
                    }
                    Container {
                        horizontalAlignment: HorizontalAlignment.Fill
                        leftPadding: ui.du(2)
                        rightPadding: ui.du(2)
                        // White edge, so that other phones can read the code in the dark theme too.
                        Container {
                            horizontalAlignment: HorizontalAlignment.Center
                            background: Color.White
                            leftPadding: ui.du(1)
                            rightPadding: ui.du(1)
                            topPadding: ui.du(1)
                            bottomPadding: ui.du(1)
                            ImageView {
                                image: _barcodes.image("qr", "https://ko-fi.com/akosjuhaszme", 370, 370)
                                scalingMethod: ScalingMethod.AspectFit
                                preferredWidth: 370
                                preferredHeight: 370
                            }
                        }
                        Label {
                            text: "ko-fi.com/akosjuhaszme"
                            horizontalAlignment: HorizontalAlignment.Center
                        }
                        Button {
                            text: qsTr("Open Ko-fi")
                            horizontalAlignment: HorizontalAlignment.Fill
                            onClicked: kofiInvoke.trigger("bb.action.OPEN")
                        }
                    }
                }

                // Help
                Container {
                    visible: tabs.selectedIndex == 1
                    horizontalAlignment: HorizontalAlignment.Fill
                    InfoSection {
                        title: qsTr("Cards")
                        text: qsTr("Add card: scan the barcode, or type the number.") + "\n" +
                          qsTr("Tap a card to show its barcode. Hold it to edit or delete it.") + "\n" +
                          qsTr("Menu: sort, back up, restore, or import from Catima.")
                    }
                    InfoSection {
                        title: qsTr("Documents")
                        text: qsTr("Documents are encrypted with a PIN of their own. They are not in the card backup: use Encrypted backup on the Documents page.") + "\n" +
                          qsTr("They do not replace the originals.")
                    }
                    InfoSection {
                        title: qsTr("Keys")
                        text: qsTr("C: add a card or document") + "\n" +
                          qsTr("Q: barcode of the favourite card") + "\n" +
                          qsTr("D: documents") + "\n" +
                          qsTr("E: edit what is open") + "\n" +
                          qsTr("L: lock the documents") + "\n" +
                          qsTr("T / B: top / bottom of the list") + "\n" +
                          qsTr("The keys do not work while you are typing in a field.")
                    }
                }

                // Changelog
                Changelog {
                    visible: tabs.selectedIndex == 2
                }
            }
        }
    }
}
