// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    id: editPage
    property string documentId: ""
    signal cancelled()
    signal saved(string id, bool isNew)

    titleBar: TitleBar {
        title: editPage.documentId == "" ? qsTr("Add document") : qsTr("Edit document")
        dismissAction: ActionItem {
            title: qsTr("Cancel")
            onTriggered: editPage.cancelled()
        }
        acceptAction: ActionItem {
            title: qsTr("Save")
            onTriggered: editPage.save()
        }
    }

    function pad(number, length) {
        var text = "" + number;
        while (text.length < length)
            text = "0" + text;
        return text;
    }

    function selectType(key) {
        for (var i = 0; i < typeDropDown.count(); ++i) {
            if (typeDropDown.at(i).value == key) {
                typeDropDown.setSelectedIndex(i);
                return;
            }
        }
    }

    function load(id) {
        documentId = id;
        if (id == "")
            return;
        var doc = _docs.document(id);
        selectType(doc.type);
        titleField.text = doc.title;
        numberField.text = doc.number;
        holderField.text = doc.holder;
        issuerField.text = doc.issuer;
        notesField.text = doc.notes;
        if (doc.expiry != "") {
            var parts = doc.expiry.split("-");
            // Noon keeps the day the same whatever the time zone does.
            expiryPicker.value = new Date(parseInt(parts[0], 10), parseInt(parts[1], 10) - 1, parseInt(parts[2], 10), 12);
            expiryToggle.checked = true;
        }
    }

    function save() {
        var expiry = "";
        if (expiryToggle.checked) {
            var date = expiryPicker.value;
            expiry = pad(date.getFullYear(), 4) + "-" + pad(date.getMonth() + 1, 2) + "-" + pad(date.getDate(), 2);
        }
        var result = _docs.save({
            "id": documentId,
            "type": typeDropDown.selectedOption ? typeDropDown.selectedOption.value : "other",
            "title": titleField.text,
            "number": numberField.text,
            "holder": holderField.text,
            "issuer": issuerField.text,
            "expiry": expiry,
            "notes": notesField.text
        });
        if (result.error) {
            errorLabel.text = result.error;
            return;
        }
        errorLabel.text = "";
        var isNew = documentId == "";
        documentId = result.id; // a second tap on Save updates the document instead of adding it again
        editPage.saved(result.id, isNew);
    }

    ScrollView {
        Container {
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            topPadding: ui.du(2)
            bottomPadding: ui.du(2)

            Label {
                id: errorLabel
                visible: text != ""
                multiline: true
                textStyle.color: Color.Red
            }
            DropDown {
                id: typeDropDown
                title: qsTr("Type")
                onCreationCompleted: {
                    var keys = _docs.typeKeys();
                    for (var i = 0; i < keys.length; ++i) {
                        var option = optionDefinition.createObject();
                        option.text = _docs.typeLabel(keys[i]);
                        option.value = keys[i];
                        typeDropDown.add(option);
                    }
                    typeDropDown.setSelectedIndex(0);
                }
                attachedObjects: [
                    ComponentDefinition {
                        id: optionDefinition
                        Option {}
                    }
                ]
            }
            Label { text: qsTr("Title (optional)") }
            TextField {
                id: titleField
                hintText: qsTr("The type is used when empty")
            }
            Label { text: qsTr("Document number (optional)") }
            TextField {
                id: numberField
                hintText: ""
                // Keep document numbers out of the keyboard's learned words.
                input.flags: TextInputFlag.PredictionOff | TextInputFlag.AutoCorrectionOff | TextInputFlag.SpellCheckOff
            }
            Label { text: qsTr("Name on the document (optional)") }
            TextField {
                id: holderField
                hintText: ""
            }
            Label { text: qsTr("Country or issuer (optional)") }
            TextField {
                id: issuerField
                hintText: ""
            }
            Container {
                topPadding: ui.du(2)
                layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
                Label {
                    text: qsTr("Has an expiry date")
                    verticalAlignment: VerticalAlignment.Center
                    layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                }
                ToggleButton {
                    id: expiryToggle
                    checked: false
                }
            }
            DateTimePicker {
                id: expiryPicker
                visible: expiryToggle.checked
                title: qsTr("Expiry date")
                mode: DateTimePickerMode.Date
                value: new Date()
            }
            Label { text: qsTr("Notes (optional)") }
            TextArea {
                id: notesField
                preferredHeight: ui.du(15)
            }
            Label {
                visible: editPage.documentId == ""
                text: qsTr("You can add the photos after saving.")
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
        }
    }
}
