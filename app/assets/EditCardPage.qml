// SPDX-License-Identifier: MIT
import bb.cascades 1.4
import bb.cascades.pickers 1.0
import bb.system 1.2

Page {
    id: editPage
    property variant cardId: 0
    property string colorHex: "#1e88e5"
    signal done()
    signal scanRequested()

    titleBar: TitleBar {
        title: editPage.cardId == 0 ? qsTr("Add card") : qsTr("Edit card")
        dismissAction: ActionItem {
            title: qsTr("Cancel")
            onTriggered: editPage.done()
        }
        acceptAction: ActionItem {
            title: qsTr("Save")
            onTriggered: editPage.save()
        }
    }

    actions: [
        ActionItem {
            title: qsTr("Scan barcode")
            imageSource: "asset:///images/ic_scan.png"
            ActionBar.placement: ActionBarPlacement.Signature
            onTriggered: editPage.scanRequested()
        }
    ]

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

            Label { text: qsTr("Name") }
            TextField {
                id: nameField
                hintText: qsTr("e.g. Coffee Club")
            }

            Label { text: qsTr("Issuer (optional)") }
            TextField {
                id: issuerField
                hintText: qsTr("Shop or company")
            }

            DropDown {
                id: formatDropDown
                title: qsTr("Barcode type")
                onCreationCompleted: {
                    var keys = _cards.formatKeys();
                    for (var i = 0; i < keys.length; ++i) {
                        var option = optionDefinition.createObject();
                        option.text = _cards.formatLabel(keys[i]);
                        option.value = keys[i];
                        formatDropDown.add(option);
                    }
                    formatDropDown.setSelectedIndex(0);
                }
                attachedObjects: [
                    ComponentDefinition {
                        id: optionDefinition
                        Option {}
                    }
                ]
            }

            Label { text: qsTr("Card number") }
            Container {
                layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
                TextField {
                    id: numberField
                    hintText: qsTr("Type it or scan the barcode")
                    verticalAlignment: VerticalAlignment.Center
                    layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                }
                Button {
                    text: qsTr("Scan")
                    imageSource: "asset:///images/ic_scan.png"
                    verticalAlignment: VerticalAlignment.Center
                    onClicked: editPage.scanRequested()
                }
            }

            DropDown {
                id: colorDropDown
                title: qsTr("Colour")
                Option { text: qsTr("Blue");   value: "#1e88e5"; selected: true }
                Option { text: qsTr("Red");    value: "#e53935" }
                Option { text: qsTr("Green");  value: "#43a047" }
                Option { text: qsTr("Orange"); value: "#fb8c00" }
                Option { text: qsTr("Purple"); value: "#8e24aa" }
                Option { text: qsTr("Teal");   value: "#00897b" }
                Option { text: qsTr("Grey");   value: "#757575" }
                Option { text: qsTr("Black");  value: "#212121" }
            }

            Label { text: qsTr("Notes (optional)") }
            TextArea {
                id: notesField
                preferredHeight: ui.du(15)
            }
            Label { text: qsTr("Photos (optional)") }
            Label {
                visible: editPage.cardId == 0
                text: qsTr("Save the card first, then edit it to add photos.")
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            Container {
                visible: editPage.cardId != 0
                layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
                Button {
                    text: qsTr("Front photo")
                    layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                    onClicked: { photoPicker.side = "front"; photoPicker.open(); }
                }
                Button {
                    text: qsTr("Back photo")
                    layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                    onClicked: { photoPicker.side = "back"; photoPicker.open(); }
                }
            }
            Button {
                id: removeFront
                visible: false
                text: qsTr("Remove front photo")
                horizontalAlignment: HorizontalAlignment.Fill
                onClicked: {
                    _cards.removePhoto(editPage.cardId, "front");
                    editPage.showPhotoState();
                }
            }
            Button {
                id: removeBack
                visible: false
                text: qsTr("Remove back photo")
                horizontalAlignment: HorizontalAlignment.Fill
                onClicked: {
                    _cards.removePhoto(editPage.cardId, "back");
                    editPage.showPhotoState();
                }
            }
        }
    }

    attachedObjects: [
        FilePicker {
            id: photoPicker
            property string side: "front"
            type: FileType.Picture
            title: qsTr("Choose a photo")
            onFileSelected: {
                if (!_cards.setPhoto(editPage.cardId, side, selectedFiles[0])) {
                    photoToast.body = qsTr("Could not read this picture.");
                    photoToast.show();
                }
                editPage.showPhotoState();
            }
        },
        SystemToast { id: photoToast }
    ]

    function showPhotoState() {
        removeFront.visible = _cards.photoPath(cardId, "front") != "";
        removeBack.visible = _cards.photoPath(cardId, "back") != "";
    }

    function selectByValue(dropDown, value) {
        for (var i = 0; i < dropDown.count(); ++i) {
            if (dropDown.at(i).value == value) {
                dropDown.setSelectedIndex(i);
                return true;
            }
        }
        return false;
    }

    function applyScan(number, format) {
        numberField.text = number;
        selectByValue(formatDropDown, format);
        errorLabel.text = "";
        if (nameField.text == "")
            nameField.requestFocus();
    }

    function load(id) {
        cardId = id;
        if (id == 0)
            return;
        var card = _cards.card(id);
        if (!card.name)
            return;
        nameField.text = card.name;
        issuerField.text = card.issuer;
        numberField.text = card.number;
        notesField.text = card.notes;
        selectByValue(formatDropDown, card.format);
        if (!selectByValue(colorDropDown, card.colorHex)) {
            // An imported card can have any colour: keep it unless another one is chosen.
            var option = optionDefinition.createObject();
            option.text = qsTr("Current colour");
            option.value = card.colorHex;
            colorDropDown.add(option);
            colorDropDown.setSelectedIndex(colorDropDown.count() - 1);
        }
        showPhotoState();
    }

    function save() {
        var format = formatDropDown.selectedOption ? formatDropDown.selectedOption.value : "";
        var color = colorDropDown.selectedOption ? colorDropDown.selectedOption.value : colorHex;
        var error = _cards.save({
            "id": cardId,
            "name": nameField.text,
            "issuer": issuerField.text,
            "number": numberField.text,
            "format": format,
            "colorHex": color,
            "notes": notesField.text
        });
        errorLabel.text = error;
        if (error == "")
            done();
    }
}
