# Third-party notices

`firmware/components/zectrix_board/` is copied from itopinion/zectrix-note4-epd-demo (MIT), including its original headers and license. Its audio codec, RTC, charging and NFC adapters are based on the sources credited by that project. Its original third-party notices are retained in `firmware/components/zectrix_board/THIRD_PARTY_NOTICES.md`.

The four-color panel sequence and GPIO map follow the MIT-licensed LazyYoun/youn-ink-fourcolor-firmware `2bp` branch. The license is in `firmware/NOTE4C-REFERENCE-LICENSE`. That four-color implementation does not use the monochrome driver.

Barlow and Barlow Condensed by Jeremy Tribby are distributed under the SIL Open Font License in `assets/OFL.txt`. The generated embedded bitmap fonts are derived from these fonts.

ESP-IDF and its component dependencies retain their upstream licenses. They are downloaded at build time, not relicensed by this project.

Open-Meteo weather is attributed in every generated forecast image and in the companion UI. OpenStreetMap is used by the optional NFC map link; no map tiles are bundled.

The monochrome NOTE4 target additionally uses the MIT-licensed SSD2683 driver from `itopinion/zectrix-note4-epd-demo`, vendored in `firmware/components/zectrix_epd` with its license. This driver is compiled as the display implementation only for the NOTE4 build.


The copied board directory retains its upstream notice file for provenance.
References in that notice to TRMNL16 and demonstration artwork describe the
upstream project: those font tables and images are not included in this export.
Only the Barlow fonts listed above and Paperplane's procedural artwork are used.

`vendor/cjson` contains unmodified cJSON 1.7.19 sources and MIT license from
DaveGamble/cJSON. The simulator fetches Esprite at the pinned revision recorded
in its CMake file; Esprite and its dependencies retain their upstream licenses.
Python dependencies are installed from the pinned requirements file, not vendored.
