import QtQuick 2.0

// the unit offers apps no keyboard. All that a name or a password of a network can consist of
Column {
    id: keys
    property bool big: false
    property bool signs: false
    signal press(string key)                       // "": take the last one away
    signal done()
    spacing: 8
    Repeater {
        model: keys.signs ? ["1234567890", "!\"#$%&'()*", "+,-./:;<>=", "?@[\\]^_\x60{|", "}~"] : ["1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm.:_"]
        Row {
            property string letters: modelData
            spacing: 8
            Repeater {
                model: parent.letters.length
                Rectangle {
                    property string key: keys.big && !keys.signs ? parent.letters.charAt(index).toUpperCase() : parent.letters.charAt(index)
                    objectName: "key" + key
                    width: (keys.width - 72) / 10; height: keys.signs ? 54 : 70; radius: 14
                    color: hit.pressed ? plane.chosen : plane.raised
                    Text { anchors.centerIn: parent; text: parent.key; textFormat: Text.PlainText; color: plane.ink; font.pixelSize: 30 }
                    MouseArea { id: hit; anchors.fill: parent; onClicked: keys.press(parent.key) }
                }
            }
        }
    }
    Row {
        spacing: 8
        Press { objectName: "keyBig"; width: 110; height: 70; radius: 14; strong: keys.big && !keys.signs; label: "ABC"; onHit: { if (keys.signs) keys.signs = false; else keys.big = !keys.big; } }
        Press { objectName: "keySigns"; width: 110; height: 70; radius: 14; strong: keys.signs; label: "#+="; onHit: keys.signs = !keys.signs }
        Press { objectName: "keySpace"; width: keys.width - 110 * 2 - 150 * 2 - 32; height: 70; radius: 14; label: "Space"; onHit: keys.press(" ") }
        Press { objectName: "keyBack"; width: 150; height: 70; radius: 14; label: "Delete"; onHit: keys.press("") }
        Press { objectName: "keyDone"; width: 150; height: 70; radius: 14; strong: true; label: "Done"; onHit: keys.done() }
    }
}
