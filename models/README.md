# 3D module assumptions

These STEP models provide recognizable KiCad assembly geometry. Dimensions controlling board fit, pins, mounting holes and connector envelopes are explicit; undocumented component heights remain representative.

KiCad footprint coordinates are authored in X/right and Y/down. Generated STEP geometry preserves X and mirrors Y so every feature lands on the corresponding KiCad footprint coordinate.

| Module | Board envelope (mm) | Integration datum | Main assumptions |
| --- | --- | --- | --- |
| ESP32-S3 DevKitC-compatible N16R8 | 25.86 x 63.90 | Two 1x22 female sockets at x = +/-11.43; antenna end at pins 1/44, USB end at pins 22/23 | Module PCB bottom Z = 8.5; header geometry follows the official DevKitC-1 footprint, while carrier components beyond the exact WROOM module are representative |
| E01-ML01DP5 | 33.40 x 18.00 | Existing 2x4 socket pin centers | PCB bottom Z = 10.0; shield and SMA height representative |
| CC1101 433 MHz carrier | 36.00 x 21.00 | 2x4 socket, 2.54 mm pitch; pins 1-8 are GND, 5V, GDO0, CSN, SCK, MOSI, MISO, GDO2 | 5 V input is regulated to 3.3 V on-carrier; E07-400M10S body is 14 x 20 x 3 mm |
| CC1101 900 MHz carrier | 36.00 x 21.00 | Same 2x4 socket and pin order | Same regulated carrier and mechanics with E07-900M10S; colored band distinguishes it |
| HC-05 ZS-040 | 37.00 x 16.00 | Existing six socket pin centers | Uses the project-selected 16 mm width; daughterboard placement representative |
| ESP32-3248S035C | 101.50 x 54.90 | Footprint center and four holes | Active area 73.44 x 48.96; rear components vary by board revision |
| XL3608 | 14.00 x 25.00 | Footprint center and terminal pads | Existing footprint selects this module variant; component placement representative |
| IR A73B transmitter | 27.80 x 13.70 | 1x3 DAT/VCC/GND socket, 2.54 mm pitch | 5 V, 940 nm; PCB fork, hole locations and component heights estimated from product photos |
| IR receiver 38 kHz | 23.50 x 21.50 | 1x3 DAT/VCC/GND socket, 2.54 mm pitch | 5 V 1838-style receiver; two holes are 3.1 mm, component heights representative |

## Dimension sources

| Module | Source used for the controlled dimensions | Estimated geometry |
| --- | --- | --- |
| ESP32-S3 DevKitC-compatible N16R8 | [Espressif DevKitC-1 guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html), official KiCad footprint, and exact WROOM-1 STEP from step.parts | Carrier USB, regulator, button, and passive placement |
| E01-ML01DP5 | [Ebyte product page](https://www.cdebyte.com/products/E01-ML01DP5/2) | Shield and SMA heights |
| CC1101 433 MHz carrier | [Ebyte E07-400M10S product page](https://www.ebyte.com/product/1546.html) | Carrier regulator/passives and SMA height |
| CC1101 900 MHz carrier | [Ebyte E07-900M10S product page](https://www.ebyte.com/product/1545.html) | Carrier regulator/passives and SMA height |
| HC-05 ZS-040 | [Project footprint](../flipper_zero/Module_Boards.pretty/HC-05_ZS-040.kicad_mod) | Daughterboard and component heights |
| ESP32-3248S035C | [Project footprint](../flipper_zero/Module_Boards.pretty/ESP32-3248S035C_Display_Mechanical.kicad_mod) | Rear component placement and heights |
| XL3608 | [Project footprint](../flipper_zero/Module_Boards.pretty/XL3608_Boost_Module.kicad_mod) | Component placement and heights |
| IR A73B transmitter | [A73B listing](https://www.stemvn.vn/module-phat-hong-ngoai-ir-a73b) and [HX1838 pair dimensions](https://1688s.vn/mach-thu-phat-hong-ngoai-tu-xa-hx1838) | Fork geometry, mounting-hole locations and component heights |
| IR receiver 38 kHz | [38 kHz receiver breakout](https://www.berrybase.de/en/ir-receiver-empfaenger-38khz-mit-breakout-board) and [HX1838 pair dimensions](https://1688s.vn/mach-thu-phat-hong-ngoai-tu-xa-hx1838) | Mounting-hole locations and component heights |

step.parts supplied the exact ESP32-S3-WROOM-1 package used inside the generated N16R8 carrier. The remaining module STEP files are generated from the sources above.

No exact A73B or 1838 breakout model was available in step.parts. Their generated models use the published board envelopes and connector pitch; estimated features must be measured from the purchased boards before designing a tight enclosure.

The socket models remain separate. ESP32-S3 uses two KiCad 1x22 female socket models with a measured body top at Z = 8.5 mm; its male pins terminate inside the socket bodies without entering the carrier PCB.

