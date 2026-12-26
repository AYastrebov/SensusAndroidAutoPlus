# Android Auto+

Android Auto on the full screen of Volvo Sensus units (SPA, software 3.2), as an app of its own, by cable or Wi-Fi: picture, touch, music and spoken
directions. It changes nothing in the unit's system.

It is [OpenAuto Prodigy](https://github.com/mrmees/openauto-prodigy) for the Sensus. Prodigy itself is made for a Raspberry Pi with Qt 6; the unit has
Windows CE 7 and Qt 5.1, so its protocol and pages are written anew here. Up to 0.1.3 this app was called AAProdigy, and its files and folders still are.

Unofficial: not affiliated with Google or Volvo. "Android Auto" is a trademark of Google.

## What you need
- A Volvo with a Sensus **IHU 3.2** that has the car's own Android Auto. Not for the 3.0 (it has no decoder for the picture) or the 3.1.
- [Homebrew](https://github.com/aaayd/SPAppstore) on the unit, to install it.
- An Android phone with Android Auto set up. iPhones do not work.
- A USB cable that carries data, in the socket that the car's own Android Auto uses.
- **Auto-launch of the car's own Android Auto turned off.** When that comes to the screen, the unit closes this app.

You do not need a certificate, a change to the unit's system, or developer mode on the phone (that is for Wi-Fi only).

## Connecting
**Cable.** Plug the phone in and unlock it, then open Android Auto+, in either order. It takes some five seconds; accept what the phone asks the first time.

While the app is open, the car's own Android Auto is kept off the phone. To use that one again, close the app and plug the phone in anew.

**Wi-Fi.** On the phone, open Android Auto's settings, tap *Version* ten times and accept the developer mode. Then each time:
1. Turn on the phone's hotspot and let the car join it.
2. On the phone, in Android Auto's settings, menu at the top right: *Start head unit server*.
3. Open Android Auto+.

If the phone takes the connection but does not answer, stop its head unit server in the same menu and start it again.

## The voice button
Hold the voice button on the steering wheel for about a second, and the phone's assistant listens, as with the car's own Android Auto. A short press is
still the car's own voice control.

## The certificate
A phone only talks to a car that shows a head unit certificate signed for Android Auto. Android Auto+ ships with the public one that aasdk, OpenAuto and the
other open head units use (`assets/default-cert.pem` and `.key`, from [aasdk](https://github.com/opencardev/aasdk) — a widely shared certificate, "not a
secret", Google-issued to a radio maker). So out of the box you bring nothing, and the phone that accepted it in testing was an ordinary one.

It is shared, so Google could in principle revoke it one day. To use your own instead, put a matching `headunit.crt` and `headunit.key` on a USB stick in a
folder named `AAProdigy`; the app takes them over and they override the built-in one.

## Settings from a stick
`AAProdigy/settings.txt`, lines `name = value`: `resolution` 480/720/1080, `fps` 30/60, `size` 60-180, `wireless` 0/1, `phone_address` (if the phone is not
the network's gateway), `night` 0 car/1 day/2 night, `microphone` 0/1, `take_over` 0/1 (0: never switch the phone over ourselves), `guidance_over_radio` 0/1,
`pictures_ahead` 1-10, `protocol` 1-7 (version 1.x), `hide_clock` 0/1, `right_hand_drive` 0/1, `bluetooth_address`, `keep_pictures` 0/1

## Logs
`\HDD3\homebrew\logs\AAProdigy\view.log`, the folder all homebrew apps share, and a copy in `AAProdigy` on any USB stick. No names, numbers, titles,
streets or addresses are in them.

## Building and testing
`python build.py car <XX>` makes `build/car/*.vbf`. `python tests/run.py` runs every test (needs `pip install "unicorn>=2" pillow PySide6-Essentials ziglang`, and OpenSSL).

`core/` is the protocol and has nothing of the unit in it; `src/usb.c` and `src/net.c` are the two links, `video.c` and `screen.c` the picture, `sound.c` and `mic.c`
the sound, `car.c` driving and night, `wheel.c` the voice button, `shell.cpp` the window.
