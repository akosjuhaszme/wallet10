// SPDX-License-Identifier: MIT
// One card: its barcode as large as the screen allows, with the number below.
import bb.cascades 1.4
import bb.system 1.2

Page {
    id: cardPage
    property variant cardId: 0
    property variant openedAt: 0   // set by main.qml when the page opens (points prompt after 3 s)
    property variant navPane
    property variant card: ({})
    property int areaWidth: 0
    property int areaHeight: 0
    property bool isFavouriteCard: false
    signal editRequested(int which)

    shortcuts: [
        Shortcut { key: "e"; onTriggered: cardPage.editRequested(cardPage.cardId) }
    ]

    onCardIdChanged: {
        reloadCard();
    }

    function reloadCard() {
        card = _cards.card(cardId);
        isFavouriteCard = _cards.isFavourite(cardId);
        // Emptied first: a replaced photo has the same path and would not be read again.
        frontThumb.imageSource = "";
        backThumb.imageSource = "";
        var f = _cards.photoPath(cardId, "front");
        frontThumb.imageSource = f != "" ? "file://" + f : "";
        var b = _cards.photoPath(cardId, "back");
        backThumb.imageSource = b != "" ? "file://" + b : "";
        render();
    }

    function showPhoto(src) {
        var page = photoPageDefinition.createObject();
        page.navPane = cardPage.navPane;
        page.source = src;
        cardPage.navPane.push(page);
    }

    actions: [
        ActionItem {
            title: qsTr("Edit")
            imageSource: "asset:///images/ic_edit.png"
            ActionBar.placement: ActionBarPlacement.OnBar
            onTriggered: cardPage.editRequested(cardPage.cardId)
        },
        ActionItem {
            title: qsTr("Add / redeem points")
            imageSource: "asset:///images/ic_points.png"
            ActionBar.placement: ActionBarPlacement.OnBar
            onTriggered: {
                pointsPrompt.inputField.defaultText = "";
                pointsPrompt.show();
            }
        },
        ActionItem {
            title: qsTr("Points history")
            imageSource: "asset:///images/ic_history.png"
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: {
                var page = historyPageDefinition.createObject();
                page.cardId = cardPage.cardId;
                cardPage.navPane.push(page);
            }
        },
        ActionItem {
            title: cardPage.isFavouriteCard ? qsTr("Remove favourite") : qsTr("Set as favourite")
            imageSource: "asset:///images/ic_star.png"
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: {
                if (cardPage.isFavouriteCard)
                    _cards.removeFavourite();
                else
                    _cards.setFavourite(cardPage.cardId);
            }
        }
    ]

    attachedObjects: [
        SystemPrompt {
            id: pointsPrompt
            title: qsTr("Points")
            body: qsTr("Points to add (use a minus sign to redeem, e.g. -20):")
            inputField.emptyText: "50"
            onFinished: {
                if (value != SystemUiResult.ConfirmButtonSelection)
                    return;
                var error = _cards.addPoints(cardPage.cardId, inputFieldTextEntry(), "");
                if (error != "") {
                    pointsToast.body = error;
                    pointsToast.show();
                } else {
                    cardPage.reloadCard();
                }
            }
        },
        SystemToast {
            id: pointsToast
        },
        ComponentDefinition {
            id: historyPageDefinition
            source: "asset:///PointsHistoryPage.qml"
        },
        ComponentDefinition {
            id: photoPageDefinition
            source: "asset:///PhotoViewPage.qml"
        }
    ]

    function render() {
        if (!card.format || card.format == "none" || areaWidth <= 0 || areaHeight <= 0) {
            barcodeView.image = null;
            barcodeView.visible = false;
            return;
        }
        var image = _barcodes.image(card.format, card.number, areaWidth, areaHeight);
        barcodeView.image = image;
        barcodeView.visible = image ? true : false;
        errorLabel.visible = image ? false : true;
    }

    onCreationCompleted: {
        _cards.cardsChanged.connect(cardPage.reloadCard);
    }

    titleBar: TitleBar {
        title: card.name ? card.name : ""
    }

    Container {
        background: Color.White
        layout: StackLayout {}
        leftPadding: ui.du(2)
        rightPadding: ui.du(2)
        topPadding: ui.du(2)
        bottomPadding: ui.du(2)

        Container {
            id: barcodeArea
            layout: DockLayout {}
            horizontalAlignment: HorizontalAlignment.Fill
            layoutProperties: StackLayoutProperties {
                spaceQuota: 1
            }
            attachedObjects: [
                LayoutUpdateHandler {
                    onLayoutFrameChanged: {
                        cardPage.areaWidth = Math.floor(layoutFrame.width);
                        cardPage.areaHeight = Math.floor(layoutFrame.height);
                        cardPage.render();
                    }
                }
            ]

            ImageView {
                id: barcodeView
                horizontalAlignment: HorizontalAlignment.Center
                verticalAlignment: VerticalAlignment.Center
                scalingMethod: ScalingMethod.None
            }
            Label {
                id: errorLabel
                visible: false
                horizontalAlignment: HorizontalAlignment.Center
                verticalAlignment: VerticalAlignment.Center
                text: qsTr("This number cannot be shown as a barcode.")
                textStyle.color: Color.DarkGray
            }
        }

        Label {
            horizontalAlignment: HorizontalAlignment.Center
            text: card.number ? card.number : ""
            textStyle.base: SystemDefaults.TextStyles.BigText
            textStyle.color: Color.Black
        }
        Label {
            horizontalAlignment: HorizontalAlignment.Center
            visible: card.issuer ? true : false
            text: card.issuer ? card.issuer : ""
            textStyle.color: Color.DarkGray
        }
        Label {
            horizontalAlignment: HorizontalAlignment.Center
            text: qsTr("%1 points").arg(card.points ? card.points : 0)
            textStyle.color: Color.Black
        }
        Label {
            horizontalAlignment: HorizontalAlignment.Center
            visible: card.notes ? true : false
            text: card.notes ? card.notes : ""
            multiline: true
            textStyle.color: Color.DarkGray
            textStyle.textAlign: TextAlign.Center
        }
        Container {
            topPadding: ui.du(2)
            horizontalAlignment: HorizontalAlignment.Center
            layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
            ImageView {
                id: frontThumb
                visible: imageSource != ""
                preferredWidth: ui.du(20)
                preferredHeight: ui.du(13)
                rightMargin: ui.du(2)
                scalingMethod: ScalingMethod.AspectFit
                gestureHandlers: [ TapHandler { onTapped: cardPage.showPhoto(frontThumb.imageSource) } ]
            }
            ImageView {
                id: backThumb
                visible: imageSource != ""
                preferredWidth: ui.du(20)
                preferredHeight: ui.du(13)
                scalingMethod: ScalingMethod.AspectFit
                gestureHandlers: [ TapHandler { onTapped: cardPage.showPhoto(backThumb.imageSource) } ]
            }
        }
    }
}
