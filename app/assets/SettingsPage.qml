/* Copyright (c) 2024 Wallet10 authors.
 * SPDX-License-Identifier: MIT
 */
import bb.cascades 1.4

Page {
    titleBar: TitleBar {
        title: qsTr("Settings")
    }

    Container {
        topPadding: ui.du(3)
        leftPadding: ui.du(3)
        rightPadding: ui.du(3)

        Label {
            text: qsTr("General")
            textStyle.base: SystemDefaults.TextStyles.SubtitleText
            topMargin: ui.du(2)
        }

        Container {
            layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
            verticalAlignment: VerticalAlignment.Center
            
            Label {
                text: qsTr("Ask for points after showing a card")
                layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                verticalAlignment: VerticalAlignment.Center
            }

            ToggleButton {
                checked: _cards.promptAfterUse
                onCheckedChanged: {
                    _cards.promptAfterUse = checked;
                }
                verticalAlignment: VerticalAlignment.Center
            }
        }

        Divider { }

        DropDown {
            title: qsTr("Card view")
            Option { text: qsTr("List"); value: "list"; selected: _cards.viewMode == "list" }
            Option { text: qsTr("Grid, 2 columns"); value: "2"; selected: _cards.viewMode == "grid" && _cards.gridColumns == 2 }
            Option { text: qsTr("Grid, 3 columns"); value: "3"; selected: _cards.viewMode == "grid" && _cards.gridColumns == 3 }
            Option { text: qsTr("Grid, 4 columns"); value: "4"; selected: _cards.viewMode == "grid" && _cards.gridColumns == 4 }
            onSelectedValueChanged: {
                if (selectedValue == "list") {
                    _cards.viewMode = "list";
                } else {
                    _cards.gridColumns = parseInt(selectedValue);
                    _cards.viewMode = "grid";
                }
            }
        }
    }
}
