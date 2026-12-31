/* Copyright (c) 2013, 2014 BlackBerry Limited.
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
// Modified for Wallet10 (MIT for the changes).
import bb.cascades 1.4
import bb.system 1.2
import bb.cascades.pickers 1.0

NavigationPane {
    id: nav

    Menu.definition: MenuDefinition {
        settingsAction: SettingsActionItem {
            onTriggered: {
                var page = settingsPageDefinition.createObject();
                nav.push(page);
            }
        }
        helpAction: HelpActionItem {
            title: qsTr("About")
            onTriggered: {
                var page = aboutPageDefinition.createObject();
                page.navPane = nav;
                nav.push(page);
            }
        }
    }

    // The page on top lets go of the camera while the app is minimised or the screen is off:
    // an open viewfinder keeps the phone busy.
    property bool covered: false
    property bool asleep: false
    function updateCamera() {
        var page = nav.top;
        if (!page || !page.pauseCamera)
            return;
        if (covered || asleep)
            page.pauseCamera();
        else
            page.resumeCamera();
    }
    function appCovered() {
        covered = true;
        updateCamera();
    }
    function appShown() {
        covered = false;
        asleep = false;
        updateCamera();
    }
    function appAsleep() {
        asleep = true;
        updateCamera();
    }
    function appAwake() {
        asleep = false;
        updateCamera();
    }

    onPopTransitionEnded: {
        if (page.closeCamera)
            page.closeCamera();

        if (page.cardId && _cards.promptAfterUse) {
            var now = new Date().getTime();
            if (page.openedAt && (now - page.openedAt) > 3000) {
                pointsPrompt.cardId = page.cardId;
                pointsPrompt.inputField.defaultText = "";
                pointsPrompt.show();
            }
        }

        if (page.isDocumentsPage)
            documentsPage = undefined;
        page.destroy();
        if (documentsPage)
            documentsPage.pagePopped();
    }

    Page {
        id: listPage
        titleBar: TitleBar {
            title: qsTr("Cards")
        }

        Container {
            Container {
                layout: DockLayout {}
                layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                horizontalAlignment: HorizontalAlignment.Fill

                ListView {
                    id: cardList
                    horizontalAlignment: HorizontalAlignment.Fill
                    verticalAlignment: VerticalAlignment.Fill
                    dataModel: ArrayDataModel {
                        id: cardModel
                    }
                    layout: _cards.viewMode == "grid" ? gridLayout : listLayout
                    attachedObjects: [
                        StackListLayout { id: listLayout },
                        GridListLayout {
                            id: gridLayout
                            columnCount: _cards.gridColumns
                            cellAspectRatio: 1.4
                            horizontalCellSpacing: ui.du(1)
                            verticalCellSpacing: ui.du(1)
                        }
                    ]
                    function itemType(data, indexPath) {
                        return _cards.viewMode == "grid" ? "tile" : "";
                    }

                    listItemComponents: [
                        ListItemComponent {
                            type: "tile"
                            Container {
                                id: tileRoot
                                layout: DockLayout {}
                                horizontalAlignment: HorizontalAlignment.Fill
                                verticalAlignment: VerticalAlignment.Fill
                                background: Color.create(ListItemData.colorHex)
                                leftPadding: ui.du(1.5)
                                rightPadding: ui.du(1.5)
                                topPadding: ui.du(1.5)
                                bottomPadding: ui.du(1.5)
                                ImageView {
                                    visible: ListItemData.photo != ""
                                    imageSource: ListItemData.photo
                                    horizontalAlignment: HorizontalAlignment.Fill
                                    verticalAlignment: VerticalAlignment.Fill
                                    scalingMethod: ScalingMethod.AspectFill
                                    opacity: 0.6
                                }
                                Label {
                                    verticalAlignment: VerticalAlignment.Top
                                    text: (ListItemData.isFavourite ? "★ " : "") + ListItemData.name
                                    multiline: true
                                    textStyle.base: SystemDefaults.TextStyles.TitleText
                                    textStyle.fontWeight: FontWeight.Bold
                                    textStyle.color: Color.White
                                }
                                Label {
                                    verticalAlignment: VerticalAlignment.Bottom
                                    text: ListItemData.issuer
                                    textStyle.base: SystemDefaults.TextStyles.SmallText
                                    textStyle.color: Color.White
                                }
                                contextActions: [
                                    ActionSet {
                                        title: ListItemData.name
                                        ActionItem {
                                            title: qsTr("Edit")
                                            imageSource: "asset:///images/ic_edit.png"
                                            onTriggered: tileRoot.ListItem.view.editCard(ListItemData.id)
                                        }
                                        ActionItem {
                                            title: ListItemData.isFavourite ? qsTr("Remove favourite") : qsTr("Set as favourite")
                                            imageSource: "asset:///images/ic_star.png"
                                            onTriggered: {
                                                if (ListItemData.isFavourite) _cards.removeFavourite();
                                                else _cards.setFavourite(ListItemData.id);
                                            }
                                        }
                                        DeleteActionItem {
                                            title: qsTr("Delete")
                                            onTriggered: tileRoot.ListItem.view.deleteCard(ListItemData.id)
                                        }
                                    }
                                ]
                            }
                        },
                        ListItemComponent {
                            type: ""
                            Container {
                                id: itemRoot
                                layout: StackLayout {
                                    orientation: LayoutOrientation.LeftToRight
                                }
                                Container {
                                    minWidth: ui.du(1.5)
                                    maxWidth: ui.du(1.5)
                                    verticalAlignment: VerticalAlignment.Fill
                                    background: Color.create(ListItemData.colorHex)
                                }
                                StandardListItem {
                                    title: (ListItemData.isFavourite ? "★ " : "") + ListItemData.name
                                    description: ListItemData.issuer != "" ? ListItemData.issuer : ListItemData.number
                                    layoutProperties: StackLayoutProperties {
                                        spaceQuota: 1
                                    }
                                }
                                contextActions: [
                                    ActionSet {
                                        title: ListItemData.name
                                        ActionItem {
                                            title: qsTr("Edit")
                                            imageSource: "asset:///images/ic_edit.png"
                                            onTriggered: {
                                                itemRoot.ListItem.view.editCard(ListItemData.id);
                                            }
                                        }
                                        ActionItem {
                                            title: ListItemData.isFavourite ? qsTr("Remove favourite") : qsTr("Set as favourite")
                                            imageSource: "asset:///images/ic_star.png"
                                            onTriggered: {
                                                if (ListItemData.isFavourite)
                                                    _cards.removeFavourite();
                                                else
                                                    _cards.setFavourite(ListItemData.id);
                                            }
                                        }
                                        DeleteActionItem {
                                            title: qsTr("Delete")
                                            onTriggered: {
                                                itemRoot.ListItem.view.deleteCard(ListItemData.id);
                                            }
                                        }
                                    }
                                ]
                            }
                        }
                    ]

                    onTriggered: {
                        var data = dataModel.data(indexPath);
                        if (data) {
                            _cards.markUsed(data.id);
                            var page = cardPageDefinition.createObject();
                            page.navPane = nav;
                            page.editRequested.connect(nav.editCard);
                            page.cardId = data.id;
                            page.openedAt = new Date().getTime();
                            nav.push(page);
                        }
                    }

                    function editCard(id) {
                        nav.openEditor(id, false);
                    }

                    function deleteCard(id) {
                        // Delete at once; the bar under the list offers Undo. Nothing may follow remove():
                        // it reloads the list, which destroys the item whose menu called this.
                        undoBar.offered = true;
                        _cards.remove(id);
                    }
                }

                Label {
                    id: emptyLabel
                    text: qsTr("No cards yet. Tap \"Add card\" to add your first one.")
                    multiline: true
                    textStyle.textAlign: TextAlign.Center
                    horizontalAlignment: HorizontalAlignment.Center
                    verticalAlignment: VerticalAlignment.Center
                    visible: false
                }
            }
            UndoBar {
                id: undoBar
                name: _cards.removedName
                onUndo: nav.undoDelete()
            }
        }

        // The letters of the phone's own apps. They do not fire while a text field has focus.
        shortcuts: [
            Shortcut { key: "t"; onTriggered: cardList.scrollToPosition(ScrollPosition.Beginning, ScrollAnimation.Smooth) },
            Shortcut { key: "b"; onTriggered: cardList.scrollToPosition(ScrollPosition.End, ScrollAnimation.Smooth) },
            // C: add a card, D: documents, Q: the quick barcode.
            Shortcut { key: "c"; onTriggered: nav.openEditor(0, false) },
            Shortcut { key: "d"; onTriggered: nav.openDocuments() },
            Shortcut { key: "q"; onTriggered: if (nav.hasFavouriteCard) nav.openCard(_cards.favouriteCardId()) }
        ]

        actions: [
            ActionItem {
                title: qsTr("Add card")
                imageSource: "asset:///images/ic_add.png"
                ActionBar.placement: ActionBarPlacement.Signature
                onTriggered: {
                    nav.openEditor(0, false);
                }
            },
            ActionItem {
                title: qsTr("Quick barcode")
                imageSource: "asset:///images/ic_barcode.png"
                enabled: nav.hasFavouriteCard
                ActionBar.placement: ActionBarPlacement.OnBar
                onTriggered: {
                    nav.openCard(_cards.favouriteCardId());
                }
            },
            ActionItem {
                title: qsTr("Documents")
                imageSource: "asset:///images/ic_document.png"
                ActionBar.placement: ActionBarPlacement.OnBar
                onTriggered: nav.openDocuments()
            },
            ActionItem {
                // Always enabled: on the phone the menu kept showing it grey after a delete.
                title: qsTr("Undo delete")
                imageSource: "asset:///images/ic_undo.png"
                ActionBar.placement: ActionBarPlacement.InOverflow
                onTriggered: nav.undoDelete()
            },
            ActionItem {
                title: qsTr("Sort")
                imageSource: "asset:///images/ic_sort.png"
                ActionBar.placement: ActionBarPlacement.InOverflow
                onTriggered: {
                    var mode = _cards.sortMode; // a property: with () it is an error in QML
                    sortDialog.clearList();
                    sortDialog.appendItem(qsTr("By name"), true, mode == "name");
                    sortDialog.appendItem(qsTr("By issuer"), true, mode == "issuer");
                    sortDialog.appendItem(qsTr("Most used first"), true, mode == "used");
                    sortDialog.show();
                }
            },
            ActionItem {
                title: qsTr("Back up cards")
                imageSource: "asset:///images/ic_export.png"
                ActionBar.placement: ActionBarPlacement.InOverflow
                onTriggered: {
                    var result = _cards.exportBackup();
                    toast.body = result.ok && _docs.hasVault
                        ? result.message + " " + qsTr("Documents have a backup of their own: Documents > menu > Encrypted backup.") : result.message;
                    toast.show();
                }
            },
            ActionItem {
                title: qsTr("Restore / import")
                imageSource: "asset:///images/ic_import.png"
                ActionBar.placement: ActionBarPlacement.InOverflow
                onTriggered: {
                    importPicker.open();
                }
            }
        ]

        attachedObjects: [
            ComponentDefinition {
                id: editPageDefinition
                source: "asset:///EditCardPage.qml"
            },
            ComponentDefinition {
                id: scanPageDefinition
                source: "asset:///ScanPage.qml"
            },
            ComponentDefinition {
                id: aboutPageDefinition
                source: "asset:///AboutPage.qml"
            },
            ComponentDefinition {
                id: cardPageDefinition
                source: "asset:///CardPage.qml"
            },
            ComponentDefinition {
                id: settingsPageDefinition
                source: "asset:///SettingsPage.qml"
            },
            ComponentDefinition {
                id: documentsPageDefinition
                source: "asset:///DocumentsPage.qml"
            },
            SystemPrompt {
                id: pointsPrompt
                property variant cardId: 0
                title: qsTr("Points earned or redeemed?")
                body: qsTr("Enter a number (negative to redeem)")
                inputField.emptyText: "0"
                onFinished: {
                    if (result == SystemUiResult.ConfirmButtonSelection && inputFieldTextEntry() != "") {
                        var err = _cards.addPoints(cardId, inputFieldTextEntry(), "");
                        if (err != "") {
                            toast.body = err;
                            toast.show();
                        }
                    }
                }
            },
            SystemToast {
                id: toast
            },
            SystemListDialog {
                id: sortDialog
                title: qsTr("Sort cards")
                selectionMode: ListSelectionMode.Single
                onFinished: {
                    if (value != SystemUiResult.ConfirmButtonSelection || selectedIndices.length == 0)
                        return;
                    var modes = ["name", "issuer", "used"];
                    _cards.setSortMode(modes[selectedIndices[0]]);
                }
            },
            FilePicker {
                id: importPicker
                title: qsTr("Wallet10 backup (.json) or Catima export (.csv)")
                type: FileType.Other
                mode: FilePickerMode.Picker
                filter: ["*.json", "*.csv"]
                onFileSelected: {
                    if (selectedFiles.length == 0)
                        return;
                    var result = _cards.importFile(selectedFiles[0]);
                    toast.body = result.message;
                    toast.show();
                }
            }
        ]
    }

    property variant editor
    property bool scanForNewCard: false
    property bool hasFavouriteCard: false

    property variant documentsPage

    function openDocuments() {
        if (documentsPage)
            return;
        var page = documentsPageDefinition.createObject();
        page.navPane = nav;
        documentsPage = page;
        nav.push(page);
    }

    // Takes the documents and everything opened from them off the screen in one step.
    function documentsLocked() {
        if (!documentsPage)
            return;
        documentsPage = undefined;
        var pages = nav.navigateTo(listPage);
        for (var i = 0; pages && i < pages.length; ++i)
            if (pages[i].closeCamera)
                pages[i].closeCamera();
    }

    onNavigateToTransitionEnded: {
        for (var i = 0; i < pages.length; ++i)
            pages[i].destroy();
    }

    function undoDelete() {
        var name = _cards.removedName;
        if (name == "")
            toast.body = qsTr("There is no deleted card to bring back.");
        else if (_cards.undoRemove())
            toast.body = qsTr("\"%1\" restored").arg(name);
        else
            toast.body = qsTr("The card could not be restored.");
        toast.show();
    }

    function openCard(id) {
        if (!id)
            return;
        _cards.markUsed(id);
        var page = cardPageDefinition.createObject();
        page.navPane = nav;
        page.editRequested.connect(nav.editCard);
        page.cardId = id;
        page.openedAt = new Date().getTime();
        nav.push(page);
    }

    function editCard(id) {
        openEditor(id, false);
    }

    function openEditor(id, scanFirst) {
        if (scanFirst) {
            // Scan first; the editor opens with the result (see handleScan).
            openScanner(true);
            return;
        }
        var page = editPageDefinition.createObject();
        page.load(id);
        page.done.connect(nav.popEditor);
        page.scanRequested.connect(nav.openScanner);
        editor = page;
        nav.push(page);
    }

    function openScanner(forNewCard) {
        // Called without an argument from the editor's "Scan barcode" action.
        scanForNewCard = forNewCard ? true : false;
        var page = scanPageDefinition.createObject();
        page.scanned.connect(nav.handleScan);
        nav.push(page);
    }

    function handleScan(number, format) {
        if (scanForNewCard) {
            scanForNewCard = false;
            nav.pop();
            openEditor(0, false);
            editor.applyScan(number, format);
            return;
        }
        if (editor)
            editor.applyScan(number, format);
        nav.pop();
    }

    function popEditor() {
        nav.pop();
    }

    function reload() {
        cardModel.clear();
        var all = _cards.cards();
        cardModel.append(all);
        emptyLabel.visible = all.length == 0;
        hasFavouriteCard = _cards.favouriteCardId() != 0;
    }

    onCreationCompleted: {
        Application.thumbnail.connect(nav.appCovered);
        Application.invisible.connect(nav.appCovered);
        Application.fullscreen.connect(nav.appShown);
        Application.asleep.connect(nav.appAsleep);
        Application.awake.connect(nav.appAwake);
        _cards.cardsChanged.connect(nav.reload);
        _cards.viewChanged.connect(nav.reload);
        _docs.locked.connect(nav.documentsLocked);
        reload();
    }
}
