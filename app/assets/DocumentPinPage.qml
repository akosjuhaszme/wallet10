// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    id: pinPage
    titleBar: TitleBar {
        title: qsTr("PIN and locking")
    }

    function pinDone(error) {
        messageLabel.text = error == "" ? qsTr("The PIN has been changed.") : error;
    }

    function change() {
        var error = _docs.changePin(oldField.text, newField.text, repeatField.text);
        messageLabel.text = error;
        if (error == "") {
            oldField.text = "";
            newField.text = "";
            repeatField.text = "";
        }
    }

    onCreationCompleted: {
        _docs.pinFinished.connect(pinPage.pinDone);
    }

    ScrollView {
        Container {
            leftPadding: ui.du(3)
            rightPadding: ui.du(3)
            topPadding: ui.du(3)
            bottomPadding: ui.du(3)

            DropDown {
                title: qsTr("Ask for the PIN again")
                Option { text: qsTr("At once after leaving the app"); value: 0; selected: _docs.lockMinutes == 0 }
                Option { text: qsTr("After 1 minute"); value: 1; selected: _docs.lockMinutes == 1 }
                Option { text: qsTr("After 5 minutes"); value: 5; selected: _docs.lockMinutes == 5 }
                Option { text: qsTr("After 15 minutes"); value: 15; selected: _docs.lockMinutes == 15 }
                onSelectedValueChanged: {
                    if (selectedValue !== undefined)
                        _docs.lockMinutes = selectedValue;
                }
            }

            Header {
                title: qsTr("Change PIN")
                topMargin: ui.du(4)
            }
            TextField {
                id: oldField
                enabled: !_docs.busy
                hintText: qsTr("Current PIN")
                inputMode: TextFieldInputMode.Password
            }
            TextField {
                id: newField
                enabled: !_docs.busy
                hintText: qsTr("New PIN (at least 6 characters)")
                inputMode: TextFieldInputMode.Password
            }
            TextField {
                id: repeatField
                enabled: !_docs.busy
                hintText: qsTr("Repeat the new PIN")
                inputMode: TextFieldInputMode.Password
            }
            Button {
                text: qsTr("Change PIN")
                enabled: !_docs.busy
                horizontalAlignment: HorizontalAlignment.Center
                onClicked: pinPage.change()
            }
            Label {
                id: messageLabel
                visible: text != ""
                multiline: true
            }
        }
    }
}
