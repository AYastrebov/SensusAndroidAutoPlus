import QtQuick 2.0

// a line of settings: its name, and the values side by side; the one that is used is lit
Card {
    id: me
    property string name: ""
    property string hint: ""
    property variant values: []
    property variant texts: []
    property int now: 0
    property int what: 0
    height: 90
    Text { x: 24; height: parent.height - (me.hint === "" ? 0 : 26); verticalAlignment: Text.AlignVCenter; text: me.name; color: plane.ink; font.pixelSize: 25; font.bold: true }
    Text { x: 24; y: 54; text: me.hint; color: plane.soft; font.pixelSize: 20 }
    Row {
        anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
        spacing: 6
        Repeater {
            model: me.values.length
            Rectangle {
                width: (420 - 6 * (me.values.length - 1)) / me.values.length; height: 62; radius: 31
                color: me.values[index] === me.now ? "#5050f8" : plane.highest
                Text { anchors.centerIn: parent; text: me.texts[index]; color: me.values[index] === me.now ? "#eae8ff" : plane.soft; font.pixelSize: 22; font.bold: me.values[index] === me.now }
                MouseArea { anchors.fill: parent; onClicked: plane.command(me.what, me.values[index]) }
            }
        }
    }
}
