import QtQuick 2.0

// a round button with a sign
Item {
    id: me
    property string sign: ""
    property bool strong: false
    signal hit()
    width: 84; height: 84
    Rectangle { anchors.fill: parent; radius: width / 2; color: area.pressed ? plane.primary : me.strong ? plane.highest : "transparent" }
    Image { anchors.centerIn: parent; width: 56; height: 56; source: "icons/" + me.sign + (plane.night ? "-night.png" : "-day.png") }
    MouseArea { id: area; anchors.fill: parent; onClicked: me.hit() }
}
