// SPDX-License-Identifier: MIT
// Bar under a list after something was deleted. Stays until Undo or Hide is tapped; Hide only
// hides the bar, "Undo delete" in the page's menu keeps working.
import bb.cascades 1.4

Container {
    id: bar
    property string name: ""   // what was deleted; empty when there is nothing to undo
    property bool dismissed: false
    signal undo()

    onNameChanged: dismissed = false

    visible: name != "" && !dismissed
    horizontalAlignment: HorizontalAlignment.Fill
    background: Color.create("#0098f0")
    leftPadding: ui.du(2)
    rightPadding: ui.du(2)
    topPadding: ui.du(1.5)
    bottomPadding: ui.du(1.5)
    layout: StackLayout { orientation: LayoutOrientation.LeftToRight }

    Label {
        text: qsTr("\"%1\" deleted").arg(bar.name)
        textStyle.color: Color.White
        verticalAlignment: VerticalAlignment.Center
        layoutProperties: StackLayoutProperties { spaceQuota: 1 }
    }
    Button {
        text: qsTr("Undo")
        preferredWidth: ui.du(24)
        verticalAlignment: VerticalAlignment.Center
        onClicked: bar.undo()
    }
    Button {
        text: qsTr("Hide")
        preferredWidth: ui.du(18)
        verticalAlignment: VerticalAlignment.Center
        onClicked: bar.dismissed = true
    }
}
