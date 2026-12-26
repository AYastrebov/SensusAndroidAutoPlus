# Android Auto+ in detail

## Only for the IHU 3.2
The app's program is built for the processors of both the 3.0 and the 3.2, but it could not show a picture on a 3.0. It decodes the phone's video with
`libomxr_core.dll`, which only the 3.2 has. The 3.0 decodes on a separate processor, through other drivers, and this app has no code for that.

Which hardware a 3.1 has is not known, so it is left out as well.

## Wi-Fi: once, on the phone
Open Android Auto's settings, tap *Version* ten times and accept the developer mode. After that the menu at the top right has *Start head unit server*.

If the phone takes the connection but does not answer, stop its head unit server in the same menu and start it again.

## Beside the car's own Android Auto
While Android Auto+ is open, the car's own Android Auto is kept off the phone. To use that one again, close the app and plug the phone in anew.

Its auto-launch has to be off, because the unit closes this app when the car's own one comes to the screen.

## The voice button
From 1.0.1-beta on: hold the voice button on the steering wheel for about a second, and the phone's assistant listens, as with the car's own Android Auto. A short press is
still the car's own voice control.

## The certificate
A phone only talks to a car that shows a head unit certificate signed for Android Auto. Android Auto+ ships with the public one that aasdk, OpenAuto and the
other open head units use (`assets/default-cert.pem` and `default-key.pem`, from [aasdk](https://github.com/opencardev/aasdk) — a widely shared certificate, "not a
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

## Names
Up to 0.1.3 this app was called AAProdigy, and its files and folders still are. OpenAuto Prodigy itself is made for a Raspberry Pi with Qt 6; the unit has
Windows CE 7 and Qt 5.1, so its protocol and pages are written anew here.

## Building and testing
`python build.py car <XX>` makes `build/car/*.vbf`. `python tests/run.py` runs every test (needs `pip install "unicorn>=2" pillow PySide6-Essentials ziglang`, and OpenSSL).

`core/` is the protocol and has nothing of the unit in it; `src/usb.c` and `src/net.c` are the two links, `video.c` and `screen.c` the picture, `sound.c` and `mic.c`
the sound, `car.c` driving and night, `wheel.c` the voice button, `shell.cpp` the window.
