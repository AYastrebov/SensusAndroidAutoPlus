import QtQuick 2.0

// a button with a text
Rectangle {
    id: me
    property string label: ""
    property bool strong: false
    signal hit()
    height: 76; radius: 38
    color: area.pressed ? plane.primary : strong ? "#5050f8" : plane.highest
    Text { anchors.centerIn: parent; text: me.label; textFormat: Text.PlainText; color: area.pressed ? plane.back : me.strong ? "#eae8ff" : plane.ink; font.pixelSize: 26; font.bold: true }
    MouseArea { id: area; anchors.fill: parent; onClicked: me.hit() }
}
