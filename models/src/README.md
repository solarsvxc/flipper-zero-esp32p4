# Module models

| Script | STEP output | Purpose |
| --- | --- | --- |
| `esp32_s3_devkitc_n16r8.py` | `esp32_s3_devkitc_1_n16r8.step` | 44-pin DevKitC-compatible ESP32-S3-WROOM-1-N16R8 carrier |
| `ebyte_e01_ml01dp5.py` | `ebyte_e01_ml01dp5.step` | Ebyte nRF24L01 PA/LNA module |
| `cc1101_433mhz_module.py` | `cc1101_433mhz_module.step` | E07-400M10S CC1101 carrier |
| `cc1101_900mhz_module.py` | `cc1101_900mhz_module.step` | E07-900M10S CC1101 carrier |
| `hc05_zs040.py` | `hc05_zs040.step` | HC-05 ZS-040 board |
| `esp32_3248s035c.py` | `esp32_3248s035c.step` | 3.5-inch capacitive display board |
| `xl3608_boost_module.py` | `xl3608_boost_module.step` | Mini boost-converter board |

Run `powershell -File models/build_all.ps1` from the repository root. STEP files are written to `flipper_zero/Module_Boards.3dshapes/`.

