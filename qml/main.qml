// AAProdigy - the pages around the phone's picture, and the fingers on it, always dark, in Material Design 3 with the colours of SPAppstore. The program draws the
// picture itself, over everything here (src/screen.c), and sets the properties below from what it knows (src/shell.cpp).
import QtQuick 2.0

Item {
    id: plane
    width: 768; height: 1024

    // ---- set by the program ----
    property int safeX: 0
    property int safeY: 0
    property int safeWidth: 0
    property int safeHeight: 0
    property int freeY: 0                          // on the home screen a banner of the unit covers what is above
    property int viewX: 0                          // the phone's picture: the whole place, in the small view all that is free
    property int viewY: 0
    property int viewWidth: 0
    property int viewHeight: 0
    property int knobSize: 76                      // the two buttons on it in the small view; the program leaves holes in the picture for them
    property int knobY: 0
    property int gearX: 0
    property int fullX: 0
    property int layoutState: 0                    // 3: a place on the home screen, 4: full screen
    property int mouseOnly: 0
    property int stage: 0                          // 1 to 6: how far the connection is, 7 ended, 8 failed
    property int got: 0                            // the last step reached, kept when it fails there
    property int connected: 0
    property int projecting: 0
    property int videoBad: 0                       // 1: the decoder does not work, 2: it is left alone until the user wants it, 3: an IHU 3.0's did not start, twice
    property int planeRows: 0                      // an IHU 3.0: the unit itself draws the picture under this window, so many rows from the top of the place
    property int stockApp: 0
    property int identity: 0                       // 1: the certificate is good, 2: it cannot be used, 3: there is none, 0: not looked yet
    property bool lacking: identity > 1
    property int guiding: 0
    property int sign: 0
    property int playing: 0
    property string head: ""
    property string detail: ""
    property string turn: ""
    property string distance: ""
    property string songTitle: ""
    property string songArtist: ""
    property string cover: ""                      // the file of the song's picture
    property string phone: ""
    property string lines: ""
    property string version: ""
    property int resolution: 720
    property int fps: 30
    property int size: 100
    property int dpi: 0                            // a size of the user's own, 0: as "size" says
    property int dpiNormal: 134                    // what size 100 is in dpi
    property int dpiNew: 0
    property int asking: 0                         // a question over the settings, 1: how many dpi, 2: connect the phone anew?, 3: maps on a weak unit?
    function pickSize(v) {
        if (v === 0) { dpiNew = dpi > 0 ? dpi : Math.round(dpiNormal * size / 100); asking = 1; }
        else if (dpi > 0 || v !== size) { command(5, v); askAnew(); }
    }
    function pickDpi() { if (dpiNew !== dpi) { command(15, dpiNew); askAnew(); } else asking = 0; }
    function pickMaps(on) { if (!on) command(12, 0); else if (oldUnit) asking = 3; else mapsOn(); }
    function mapsOn() { command(12, 3); askAnew(); }     // the phone is told of the map at the start as well
    function askAnew() { asking = connected ? 2 : 0; }      // the phone is told these things once, at the start
    function connectAnew() { asking = 0; leaf = 0; command(1, 0); if (pages) command(13, 0); }
    function step(n) { dpiNew = Math.max(60, Math.min(400, dpiNew + n)); }
    property int night0: 0                         // the colours of Android Auto itself, not of these pages
    property int mic: 1
    property int wireless: 1
    property int display: 2
    property int fullScreen: 1                     // by itself, when it is opened and when the car starts
    property int oldUnit: 0                        // 1: an IHU 3.0
    property int mapHeld: 0                        // the live map is left alone, as a run ended while it was starting
    property int smallDisplay: 0                   // 1: not the 12.3-inch driver display, which alone shows a map
    property int mapView: -1                       // what the car has the driver display show, 2 is taken for the map, -1: not known
    property int map: 0                            // a small map on the driver display, 1: when no route runs, 2: always, 3: a live one
    property int pages: 0                          // 1: these pages although the phone's picture could be shown, from the small view's gear

    property int airOn: 1                          // the phone may start it by itself, over Bluetooth
    property string airName: ""                    // the car's hotspot
    property string airKey: ""
    property string airMac: ""
    property int airState: 0                       // the car is asked for it: 0 now, 1 it has told it, 2 it has not, 3 it is not asked, as that has ended the last run
    property int airMode: 0                        // the car's hotspot: 0 not known, 1 off, 2 on, 3 being turned on, 4 off, and turning it on has not worked
    property bool airOff: airOn && airKnown && (airMode === 1 || airMode === 4)
    property int airLost: 0                        // 1: the phone does not get onto it
    property bool airHand: false                   // typed in by hand
    property bool airKnown: airName !== "" && airKey.length >= 8
    property int typing: -1                        // which of these three is being typed
    property string typed: ""
    function type(k) { typed = k === "" ? typed.slice(0, -1) : typed.length < [32, 63, 17][typing] ? typed + k : typed; }
    function typeIn(n) { typed = [airName, airKey, airMac][n]; typing = n; }
    function typeDone() { command(16, typing); for (var i = 0; i < typed.length; i++) command(17, typed.charCodeAt(i)); command(18, typing); typing = -1; }

    signal fullScreenAsked()
    signal command(int what, int value)            // 1 try again, 2 back to Android Auto, 3 resolution, 4 fps, 5 size, 6 colours, 7 microphone, 8 wireless, 9 the decoder all the same, 10 a key, 11 the driver display, 12 its map, 13 the pages instead of the phone's picture, 14 full screen by itself, 15 the size in dpi, 16 17 18 a line for the hotspot: begins, a letter, is done, 19 the phone may start it by itself
    signal finger(int kind, int id, int x, int y)  // 0 down, 1 up, 2 moved, 3 that was all of a move; 1/10000 of the picture

    property bool full: layoutState === 4
    property bool small: layoutState === 3
    property bool showing: (full || (small && planeRows === 0)) && projecting === 1 && videoBad === 0 && pages === 0
    property int leaf: 0                           // 0 home, 1 settings, 2 log, 3 wireless
    function openSettings() { leaf = 1; command(13, 1); fullScreenAsked(); }
    function openPhone() { if (pages) command(13, 0); else command(2, 0); }
    function openFull() { if (stage === 6 && projecting === 0 && pages === 0) command(2, 0); fullScreenAsked(); }      // left in the phone's menu: back to it at once
    onStageChanged: { if (stage < 7) got = stage; }
    onConnectedChanged: { if (!connected) { got = 0; if (asking === 2) asking = 0; } }
    onLeafChanged: { asking = 0; typing = -1; airHand = false; }
    onFullChanged: { asking = 0; typing = -1; }
    onShowingChanged: { if (showing) leaf = 0; }

    // ---- the colours, by the role they play: Material Design 3, dark, as SPAppstore ----
    property color back: "#131314"
    property color card: "#1e1f20"
    property color raised: "#2b2c2e"               // what can be pressed, and is not the main thing
    property color line: "#444746"
    property color ink: "#e3e3e3"
    property color soft: "#c4c7c5"
    property color primary: "#a8c7fa"              // the main thing to do
    property color overPrimary: "#062e6f"
    property color tonal: "#364050"
    property color overTonal: "#d7e3f8"
    property color chosen: "#004a77"               // the one that is used, and signs
    property color overChosen: "#c2e7ff"
    property color wrong: "#f2b8b5"

    Rectangle {                                    // everything outside of the app's place stays see-through
        x: plane.safeX; y: plane.safeY; width: plane.safeWidth; height: plane.safeHeight
        color: plane.showing && plane.full ? (plane.planeRows > 0 ? "transparent" : "black") : plane.back
    }

    // ---- above the small view ----
    Banner { objectName: "banner"; visible: plane.small && height >= 110; x: plane.safeX; y: plane.safeY; width: plane.safeWidth; height: plane.freeY - plane.safeY }

    // ---- the phone's picture: only the fingers on it ----
    Item {
        id: glass
        visible: plane.showing
        x: plane.viewX; y: plane.viewY; width: plane.viewWidth; height: plane.planeRows > 0 ? plane.planeRows : plane.viewHeight
        Rectangle { anchors.fill: parent; color: "black"; visible: plane.planeRows === 0 }
        function tell(kind, id, x, y) {
            plane.finger(kind, id, Math.round(x * 10000 / Math.max(1, width)), Math.round(y * 10000 / Math.max(1, height)));
        }
        MultiPointTouchArea {
            anchors.fill: parent
            enabled: plane.showing && plane.mouseOnly === 0
            minimumTouchPoints: 1; maximumTouchPoints: 5
            onPressed: { for (var i = 0; i < touchPoints.length; i++) glass.tell(0, touchPoints[i].pointId, touchPoints[i].x, touchPoints[i].y); }
            onUpdated: {
                for (var i = 0; i < touchPoints.length; i++) glass.tell(2, touchPoints[i].pointId, touchPoints[i].x, touchPoints[i].y);
                glass.tell(3, 0, 0, 0);
            }
            onReleased: { for (var i = 0; i < touchPoints.length; i++) glass.tell(1, touchPoints[i].pointId, touchPoints[i].x, touchPoints[i].y); }
            onCanceled: { for (var i = 0; i < touchPoints.length; i++) glass.tell(1, touchPoints[i].pointId, touchPoints[i].x, touchPoints[i].y); }
        }
        MouseArea {
            anchors.fill: parent
            enabled: plane.showing && plane.mouseOnly === 1
            visible: enabled
            onPressed: glass.tell(0, 0, mouse.x, mouse.y)
            onPositionChanged: { glass.tell(2, 0, mouse.x, mouse.y); glass.tell(3, 0, 0, 0); }
            onReleased: glass.tell(1, 0, mouse.x, mouse.y)
            onCanceled: glass.tell(1, 0, 0, 0)
        }
    }

    // ---- the small view with the phone's picture in it: two buttons on it, at the top right ----
    Item {
        visible: plane.showing && plane.small
        Knob { objectName: "smallGear"; strong: true; width: plane.knobSize; height: width; sign: "settings"; x: plane.gearX; y: plane.knobY; onHit: plane.openSettings() }
        Knob { objectName: "smallFull"; strong: true; width: plane.knobSize; height: width; sign: "full"; x: plane.fullX; y: plane.knobY; onHit: plane.openFull() }
    }

    // ---- the small view without it ----
    Item {
        id: tile
        visible: plane.small && !plane.showing
        x: plane.safeX + 28; y: plane.freeY + 16; width: plane.safeWidth - 56; height: plane.safeY + plane.safeHeight - plane.freeY - 32
        property bool live: plane.stage === 6
        property bool song: live && plane.songTitle !== ""
        MouseArea { anchors.fill: parent; onClicked: plane.openFull() }
        Turn { visible: tile.live && plane.guiding === 1; width: parent.width - 108; height: tile.song ? parent.height - 130 : parent.height; large: 60 }
        Column {
            visible: !(tile.live && plane.guiding === 1)
            width: parent.width - 108; spacing: 10
            y: ((tile.song ? parent.height - 130 : parent.height) - height) / 2
            Text { width: parent.width; elide: Text.ElideRight; font.pixelSize: 40; color: plane.ink; textFormat: Text.PlainText
                   text: tile.live ? "Android Auto" : plane.lacking ? "One thing is missing" : plane.head }
            Text { width: parent.width; visible: text !== ""; wrapMode: Text.WordWrap; maximumLineCount: 4; elide: Text.ElideRight; font.pixelSize: 26; color: plane.soft; textFormat: Text.PlainText
                   text: tile.live ? "Tap to open it" + (plane.phone !== "" ? ". " + plane.phone : "") : plane.lacking ? "Tap to see what" : plane.detail }
        }
        Song { visible: tile.song; anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
               height: 110 }
        Knob { objectName: "gear"; strong: true; width: 92; height: 92; sign: "settings"; anchors { right: parent.right; top: parent.top } onHit: plane.openSettings() }
    }

    // ---- in full screen, as long as there is no picture ----
    Item {
        id: page
        property int touched: -1                   // of the bar below
        visible: plane.full && !plane.showing
        x: plane.safeX + 24; y: plane.safeY + 20; width: plane.safeWidth - 48; height: plane.safeHeight - 20 - 116

        // -- home --
        Item {
            anchors.fill: parent
            visible: plane.leaf === 0
            Card {
                id: status
                width: parent.width; height: plane.lacking ? parent.height : 416
                Rectangle {
                    id: badge
                    x: 28; y: 28; width: 112; height: 112; radius: 28; color: plane.chosen
                    Image { anchors.centerIn: parent; width: 88; height: 88; source: "icons/android-on.png" }
                }
                Column {
                    anchors { left: badge.right; leftMargin: 24; right: parent.right; rightMargin: 24; verticalCenter: badge.verticalCenter }
                    Text { text: plane.phone !== "" && plane.connected ? plane.phone : "Android Auto"; textFormat: Text.PlainText; width: parent.width; elide: Text.ElideRight; color: plane.soft; font.pixelSize: 24 }
                    Text {
                        width: parent.width; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; textFormat: Text.PlainText
                        text: plane.identity === 3 ? "No certificate could be loaded" : plane.identity === 2 ? "Your certificate cannot be used"
                            : plane.videoBad ? "Connected, but there is no picture" : plane.stage === 6 && plane.projecting === 0 ? "Android Auto is connected" : plane.head
                        color: plane.stage === 8 || plane.lacking || plane.videoBad ? plane.wrong : plane.ink; font.pixelSize: 36
                    }
                }
                Text {
                    x: 28; y: 160; width: parent.width - 56; height: 104; visible: !plane.lacking
                    wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight; textFormat: Text.PlainText
                    text: plane.videoBad === 2 ? "The last run ended while the car's video decoder was starting, so it is left alone. Try it only when parked."
                        : plane.videoBad === 3 ? "The car's video decoder did not start, twice. Unplug the phone, wait ten seconds and plug it in again."
                        : plane.videoBad ? "The car's video decoder could not be used. The log says at which step." : plane.detail
                    color: plane.soft; font.pixelSize: 25
                }
                Row {                              // how far the connection is
                    x: 28; y: 268; spacing: 8; visible: !plane.lacking
                    Repeater {
                        model: ["Link", "Hello", "Secure", "Consent", "Setup", "Open", "Run"]
                        Item {
                            width: (status.width - 56 - 48) / 7; height: 32
                            property int reached: plane.stage === 6 ? 7 : Math.max(plane.got, plane.connected)
                            Rectangle {
                                id: bar
                                width: parent.width; height: 6; radius: 3
                                property bool here: index === parent.reached && plane.connected > 0 && plane.stage < 7
                                color: index < parent.reached || (index === 0 && plane.connected) || here ? plane.primary : plane.line
                                SequentialAnimation on opacity {
                                    running: bar.here && page.visible; loops: Animation.Infinite
                                    onRunningChanged: { if (!running) bar.opacity = 1; }
                                    NumberAnimation { from: 1; to: 0.3; duration: 700 }
                                    NumberAnimation { from: 0.3; to: 1; duration: 700 }
                                }
                            }
                            Text { y: 10; text: modelData; color: plane.soft; font.pixelSize: 20 }
                        }
                    }
                }
                Row {
                    x: 28; y: 322; spacing: 16; visible: !plane.lacking
                    Press { visible: plane.videoBad === 2; width: 300; strong: true; label: "Try anyway"; onHit: plane.command(9, 0) }
                    Press { visible: plane.stage === 6 && (plane.projecting === 0 || plane.pages === 1) && plane.videoBad === 0; width: 360; strong: true; label: "Back to Android Auto"; onHit: plane.openPhone() }
                    Press { width: 240; strong: plane.stage > 6; label: "Try again"; onHit: plane.command(1, 0) }
                    Press { visible: plane.wireless && plane.airOff && plane.stage < 6; width: 300; strong: true; label: "Turn on hotspot"; onHit: plane.command(20, 1) }
                }
                Column {                           // the one thing the user has to bring
                    visible: plane.lacking
                    x: 28; y: 176; width: parent.width - 56; spacing: 18
                    Text { width: parent.width; wrapMode: Text.WordWrap; color: plane.ink; font.pixelSize: 26
                           text: plane.identity === 2 ? "The two certificate files you put on the USB stick do not belong together, or are damaged. The log says more."
                                                      : "The built-in certificate could not be loaded. The app file may be damaged; reinstalling it should help. The log says more." }
                    Text { width: parent.width; wrapMode: Text.WordWrap; color: plane.soft; font.pixelSize: 26; lineHeight: 1.25; textFormat: Text.PlainText
                           text: plane.identity === 2 ? "Take those two files off the stick to fall back to the built-in certificate, or replace them with a matching headunit.crt and headunit.key."
                                                      : "Android Auto+ ships with a certificate, so normally you need bring nothing. To use your own instead, put a matching headunit.crt and headunit.key in a folder named AAProdigy on a USB stick." }
                }
            }
            Card {
                id: way
                visible: !plane.lacking && plane.stage === 6 && plane.guiding === 1
                anchors { top: status.bottom; topMargin: 16 }
                width: parent.width; height: 150
                Turn { x: 24; width: parent.width - 48; height: parent.height }
            }
            Card {
                visible: !plane.lacking && plane.stage === 6 && plane.songTitle !== ""
                anchors { bottom: parent.bottom }
                width: parent.width; height: 124
                Song { x: 24; width: parent.width - 40; height: parent.height }
            }
            Card {                                 // nothing connected: the two ways
                visible: !plane.lacking && !plane.connected
                anchors { top: status.bottom; topMargin: 16; bottom: parent.bottom }
                width: parent.width; clip: true
                Text { x: 28; y: 20; width: parent.width - 56; wrapMode: Text.WordWrap; color: plane.soft; font.pixelSize: 24; lineHeight: 1.15; textFormat: Text.PlainText
                       text: "By cable: plug the phone in and unlock it." + " It does not matter if it is plugged in already. While this app is open, the car's own Android Auto leaves the phone alone."
                           + (plane.wireless ? "\n\nWireless: the car's Wi-Fi hotspot has to be on. The phone starts when its Bluetooth connects." : "") }
            }
        }

        // -- settings --
        Column {
            objectName: "settings"; visible: plane.leaf === 1
            property int lineHeight: plane.mic ? 88 : 80       // room for one more card
            property int cardHeight: plane.mic ? 116 : 96
            id: rows
            width: parent.width; spacing: plane.mic ? 16 : 12
            Item {
                width: parent.width; height: 60
                Text { anchors.verticalCenter: parent.verticalCenter; text: "Settings"; color: plane.ink; font.pixelSize: 38 }
                Press { visible: plane.stage === 6 && plane.videoBad === 0; anchors.right: parent.right; width: 330; height: 60; strong: true; label: "Open Android Auto"; onHit: plane.openPhone() }
            }
            Card {                                 // how Android Auto looks
                width: parent.width; height: looks.height + 8
                Column {
                    id: looks
                    y: 4; width: parent.width
                    Choice { width: parent.width; height: rows.lineHeight; name: "Theme"; values: [0, 1, 2]; texts: ["Auto", "Light", "Dark"]; now: plane.night0; onPicked: plane.command(6, value) }
                    Choice { width: parent.width; height: rows.lineHeight; name: "Size"; values: [80, 100, 125, 0]; texts: ["Small", "Normal", "Large", plane.dpi > 0 ? plane.dpi + " dpi" : "DPI"]; now: plane.dpi > 0 ? 0 : plane.size; onPicked: plane.pickSize(value) }
                    Choice { width: parent.width; height: rows.lineHeight; name: "Resolution"; values: [480, 720, 1080]; texts: ["480p", "720p", "1080p"]; now: plane.resolution; onPicked: { if (value !== now) { plane.command(3, value); plane.askAnew(); } } }
                    Choice { width: parent.width; height: rows.lineHeight; name: "FPS"; values: [30, 60]; texts: ["30", "60"]; now: plane.fps; onPicked: { if (value !== now) { plane.command(4, value); plane.askAnew(); } } }
                }
            }
            Flip { objectName: "maps"; width: parent.width; height: rows.cardHeight; name: "Maps on the driver display"; now: plane.display > 0 && plane.map > 0 ? 1 : 0; onPicked: plane.pickMaps(value)
                   hint: plane.smallDisplay ? "Only the turns: a map needs the 12.3-inch display" : now && plane.mapHeld ? "Stopped after a restart. Turn off and on to retry."
                       : now && plane.mapView >= 0 && plane.mapView !== 2 ? "No map there? Set its application to Map in the car" : "Set the driver display application to Map" }
            Row {
                width: parent.width; spacing: rows.spacing
                Flip { objectName: "wifi"; visible: !plane.wireless; width: (parent.width - parent.spacing) / 2; height: rows.cardHeight; name: "Wi-Fi"; hint: "Cable only"; now: plane.wireless; onPicked: plane.command(8, value) }      // as the microphone below
                Card {
                    visible: plane.wireless === 1; width: (parent.width - parent.spacing) / 2; height: rows.cardHeight
                    Column {
                        x: 24; width: parent.width - 48; anchors.verticalCenter: parent.verticalCenter; spacing: 2
                        Text { width: parent.width; elide: Text.ElideRight; text: "Wireless"; color: plane.ink; font.pixelSize: 27 }
                        Text { objectName: "airHint"; width: parent.width; elide: Text.ElideRight; text: !plane.airOn ? "Off" : plane.airKnown ? "On" : plane.airState >= 2 ? "Hotspot not found" : "Asking the car ..."; color: plane.soft; font.pixelSize: 21 }
                    }
                    MouseArea { objectName: "air"; anchors.fill: parent; onClicked: plane.leaf = 3 }
                }
                Flip { objectName: "fullScreen"; width: (parent.width - parent.spacing) / 2; height: rows.cardHeight; name: "Full screen"; hint: "At start"; now: plane.fullScreen; onPicked: plane.command(14, value) }
            }
            Flip { objectName: "microphone"; visible: !plane.mic; width: parent.width; height: rows.cardHeight; name: "Microphone"; now: plane.mic; onPicked: plane.command(7, value) }      // only for who had it off: else there is no way back
        }

        // -- wireless: the car's hotspot --
        Item {
            objectName: "wireless"; visible: plane.leaf === 3
            anchors.fill: parent
            Text { height: 60; verticalAlignment: Text.AlignVCenter; text: "Wireless"; color: plane.ink; font.pixelSize: 38 }
            Press { anchors.right: parent.right; width: 200; height: 60; label: "Back"; onHit: plane.leaf = 1 }
            Card {
                visible: plane.typing < 0
                y: 76; width: parent.width; height: 96
                Column {
                    x: 24; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 48 - (byHand.visible ? 196 : 0) - (airTurn.visible ? 196 : 0)
                    Text { width: parent.width; elide: Text.ElideRight; text: "Car's hotspot"; color: plane.ink; font.pixelSize: 27 }
                    Text { objectName: "airFound"; width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText; color: plane.soft; font.pixelSize: 21
                           text: plane.airKnown ? plane.airName + (plane.airMode === 0 ? "" : plane.airMode === 2 ? "  -  on" : plane.airMode === 3 ? "  -  turning on ..." : "  -  off") : plane.airState === 3 ? "Not asked. Switch it off and on" : plane.airState === 2 ? "Not found yet" : plane.airOn ? "Asking the car ..." : "Not asked" }
                }
                Press { id: airTurn; objectName: "airTurn"; visible: plane.airOff && !plane.airHand; anchors { right: byHand.visible ? byHand.left : parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter } width: 180; height: 60; strong: true; label: "Turn on"; onHit: plane.command(20, 1) }
                Press { id: byHand; objectName: "byHand"; visible: plane.airState >= 2 || plane.airLost || plane.airHand; anchors { right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter } width: 180; height: 60; label: plane.airHand ? "Close" : "By hand"; onHit: plane.airHand = !plane.airHand }
            }
            Card {                                 // only if the car does not tell it
                id: hotspot
                visible: plane.airHand
                y: plane.typing < 0 ? 188 : 76; width: parent.width; height: 3 * 76 + 16
                Column {
                    y: 8; width: parent.width
                    Repeater {
                        model: ["Hotspot name", "Password", "Address (BSSID)"]
                        Item {
                            width: hotspot.width; height: 76
                            property bool here: plane.typing === index
                            property string kept: [plane.airName, plane.airKey, plane.airMac][index]
                            Text { x: 24; height: parent.height; verticalAlignment: Text.AlignVCenter; text: modelData; color: plane.ink; font.pixelSize: 27 }
                            Rectangle {
                                anchors { right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter }
                                width: 420; height: 60; radius: 16; color: plane.back; border.width: 2; border.color: parent.here ? plane.primary : plane.line
                                Text { x: 18; width: parent.width - 36; height: parent.height; verticalAlignment: Text.AlignVCenter; textFormat: Text.PlainText; font.pixelSize: 25
                                       elide: parent.parent.here ? Text.ElideLeft : Text.ElideRight
                                       text: parent.parent.here ? plane.typed + "|" : parent.parent.kept !== "" ? parent.parent.kept : index === 2 ? "Automatic" : "Tap to type"
                                       color: parent.parent.here || parent.parent.kept !== "" ? plane.ink : plane.soft }
                            }
                            MouseArea { anchors.fill: parent; onClicked: plane.typeIn(index) }
                        }
                    }
                }
            }
            Flip { objectName: "airOn"; visible: !plane.airHand; y: 188; width: parent.width; height: 96; name: "Phone starts by itself"; now: plane.airOn; onPicked: plane.command(19, value) }
            Card {
                visible: !plane.airHand
                anchors { top: parent.top; topMargin: 300; bottom: parent.bottom }
                width: parent.width
                Text { objectName: "airSteps"; x: 24; y: 14; width: parent.width - 48; height: parent.height - 24; wrapMode: Text.WordWrap; elide: Text.ElideRight; color: plane.soft; font.pixelSize: 22; lineHeight: 1.1; textFormat: Text.PlainText
                       text: (plane.airState >= 2 && !plane.airKnown ? "Open the Wi-Fi hotspot page in the car's settings once, then come back. The app reads the hotspot there.\n\n" : "")
                           + (plane.airMode === 4 ? "The car did not turn it on. Do it in the car's Wi-Fi settings.\n\n" : plane.airMode === 1 ? "The hotspot is turned on when the phone comes. The car then leaves its other Wi-Fi network.\n\n" : "")
                           + "Android Auto starts when the phone's Bluetooth connects to the car. The first time: open this app, remove the car from the phone's Bluetooth list and pair it again. Finding the hotspot can take ten minutes, once."
                           + (plane.airLost ? "\n\nThe phone does not get onto the hotspot. Tap \"By hand\" and type its BSSID. A Wi-Fi analyser app on the phone shows it." : "") }
            }
            Keyboard { visible: plane.typing >= 0; anchors.bottom: parent.bottom; width: parent.width; onPress: plane.type(key); onDone: plane.typeDone() }
        }

        // -- the last lines of the log --
        Item {
            visible: plane.leaf === 2
            anchors.fill: parent
            Text { id: logs; text: "Log"; color: plane.ink; font.pixelSize: 38 }
            Text { anchors { right: parent.right; baseline: logs.baseline }
                   text: "Android Auto+ " + plane.version; color: plane.soft; font.pixelSize: 22 }
            Card {
                anchors { top: logs.bottom; topMargin: 12; bottom: parent.bottom }
                width: parent.width; clip: true
                Text { anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 16 }
                       text: plane.lines; textFormat: Text.PlainText; color: plane.soft; font.pixelSize: 18; wrapMode: Text.WrapAnywhere }
            }
        }
    }

    // ---- the bar at the bottom ----
    Rectangle {
        visible: page.visible
        x: plane.safeX; y: plane.safeY + plane.safeHeight - 100; width: plane.safeWidth; height: 100
        color: plane.card
        Row {
            anchors.fill: parent
            Repeater {
                model: ["home", "settings", "log"]
                Item {
                    width: plane.safeWidth / 3; height: 100
                    Rectangle { x: (parent.width - width) / 2; y: 9; width: 116; height: 52; radius: 26; color: (plane.leaf === 3 ? 1 : plane.leaf) === index ? plane.chosen : page.touched === index ? plane.raised : "transparent" }
                    Image { x: (parent.width - width) / 2; y: 15; width: 40; height: 40; smooth: true; source: "icons/" + modelData + ".png" }
                    Text { y: 65; width: parent.width; horizontalAlignment: Text.AlignHCenter; text: ["Home", "Settings", "Log"][index]; font.pixelSize: 20; font.bold: (plane.leaf === 3 ? 1 : plane.leaf) === index; color: (plane.leaf === 3 ? 1 : plane.leaf) === index ? plane.ink : plane.soft }
                    MouseArea { anchors.fill: parent; onPressed: page.touched = index; onReleased: page.touched = -1; onCanceled: page.touched = -1; onClicked: { plane.leaf = index; if (index === 0 && plane.stage !== 6 && plane.pages) plane.command(13, 0); } }
                }
            }
        }
    }

    // ---- a question over all of it ----
    Item {
        visible: page.visible && plane.asking > 0
        x: plane.safeX; y: plane.safeY; width: plane.safeWidth; height: plane.safeHeight
        Rectangle { anchors.fill: parent; color: "black"; opacity: 0.6 }
        MouseArea { objectName: "beside"; anchors.fill: parent; onClicked: plane.asking = 0 }
        Rectangle {
            anchors.centerIn: parent
            width: 660; height: words.height + 56; radius: 28; color: plane.raised
            MouseArea { anchors.fill: parent }     // a finger between the buttons does not close it
            Column {
                id: words
                x: 28; y: 28; width: parent.width - 56; spacing: 24
                Text { width: parent.width; color: plane.ink; font.pixelSize: 34; text: plane.asking === 1 ? "Size in dpi" : plane.asking === 3 ? "This head unit lacks power" : "Reconnect the phone?" }
                Text { width: parent.width; wrapMode: Text.WordWrap; color: plane.soft; font.pixelSize: 25
                       text: plane.asking === 1 ? "Higher is larger. Normal is " + plane.dpiNormal + "."
                           : plane.asking === 3 ? "Don't expect good performance with maps on the driver display."
                           : "The change shows after that. Music stops for a few seconds." }
                Row {
                    visible: plane.asking === 1; spacing: 12
                    Press { width: 104; label: "-10"; onHit: plane.step(-10) }
                    Press { width: 104; label: "-1"; onHit: plane.step(-1) }
                    Text { width: 140; height: 76; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; text: plane.dpiNew; color: plane.ink; font.pixelSize: 46 }
                    Press { width: 104; label: "+1"; onHit: plane.step(1) }
                    Press { width: 104; label: "+10"; onHit: plane.step(10) }
                }
                Row {
                    spacing: 16
                    Press { width: 294; label: plane.asking === 2 ? "Later" : "Cancel"; onHit: plane.asking = 0 }
                    Press { width: 294; strong: true; label: plane.asking === 1 ? "Use this size" : plane.asking === 3 ? "Turn on anyway" : "Reconnect"
                            onHit: { if (plane.asking === 1) plane.pickDpi(); else if (plane.asking === 3) plane.mapsOn(); else plane.connectAnew(); } }
                }
            }
        }
    }
}
