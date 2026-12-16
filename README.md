# NEBULA AI

**A pocket-sized AI assistant for the ESP32-2432S028 touchscreen.**

<!-- Preview will appear after the firmware and media archive is uploaded. -->

![C++](https://img.shields.io/badge/C%2B%2B-embedded-00599C) ![ESP32](https://img.shields.io/badge/Hardware-ESP32-E7352C) ![FreeRTOS](https://img.shields.io/badge/RTOS-FreeRTOS-2E8B57) ![Version](https://img.shields.io/badge/Version-3.2-8B5CF6) ![Status](https://img.shields.io/badge/Status-experimental-orange)

## Demo

The demonstration MP4 and JPG cover are prepared in the v3.2 distribution, but are not yet uploaded to this repository.

The video and cover show the earlier purple interface (v3.1); they are **simulated interface previews**, recreated from the firmware's layout, color palette and neural-core animation. They are not recordings of physical hardware or live API responses. The response, network names and timing are illustrative.

## Overview

NEBULA AI brings a conversational AI interface to a 320 × 240 resistive touchscreen using embedded C++, Arduino-ESP32 and Groq's OpenAI-compatible API. A FreeRTOS worker handles HTTPS requests separately from the display loop, allowing the neural-core waiting animation to continue while a response is pending.

## Features implemented in the source

- Animated neural core and touchscreen chat interface
- Four persistent themes (Purple by default, Dark, Light and Green); Settings > Theme
- Groq integration using `openai/gpt-oss-20b`
- English, Russian and Ukrainian input and response-language options
- Wi-Fi scanning, password entry and reconnection; offline access to local chat and settings
- Conversation history and preferences stored in NVS, without an SD card
- Configurable assistant persona and screen brightness
- TLS certificate verification using bundled public CA roots

## Architecture

```mermaid
flowchart LR
    T[Touchscreen] --> U[UI loop]
    U --> D[Display and animation]
    U --> Q[FreeRTOS request queue]
    Q --> W[HTTPS worker]
    W --> G[Groq API]
    W --> R[Response queue]
    R --> U
    U --> N[NVS / Preferences]
```

## Getting started

**Publication status:** This repository currently contains the initial documentation and theme palette. The complete v3.2 firmware and media are prepared separately and must still be uploaded.

### Hardware and tools

- ESP32-2432S028 (CYD), 320 × 240 display; display driver and touch calibration depend on board revision
- Arduino IDE and Arduino-ESP32 board package (3.x recommended by the firmware notes)
- TFT_eSPI by Bodmer, XPT2046_Touchscreen by Paul Stoffregen, ArduinoJson 7.x
- 2.4 GHz Wi-Fi and a Groq API key

### Build and upload

1. Clone or download the repository and open `NEBULA_AI_v3_2/NEBULA_AI_v3_2.ino` in Arduino IDE. Keep the accompanying source and header files in the same sketch folder.
2. Install the dependencies and configure TFT_eSPI's `User_Setup.h` for your exact CYD revision. Enable `LOAD_GLCD`, `LOAD_FONT2` and `LOAD_FONT4`.
3. Select **ESP32 Dev Module** and the board's serial port. For a typical 4 MB CYD, use Huge APP (3 MB No OTA) if necessary.
4. Create a key at [Groq Console](https://console.groq.com/keys) and edit this line locally in `Nebula.cpp`:

   ```cpp
   static const char* const API_KEY = "";
   ```

5. Verify, upload, and select a Wi-Fi network on the touchscreen.

**Security:** Never commit your real API key, compiled firmware containing it, or a flash dump. A blank key is intentionally included in the public source. Local chat and Wi-Fi credentials are stored in NVS; do not assume that storage is encrypted. Chat context is sent to Groq for processing.

## Planned project layout (complete distribution)

```text
NEBULA_AI_v3_2/
  NEBULA_AI_v3_2.ino   Arduino sketch entry
  Nebula.cpp           UI, network and application logic
  NebulaGlyphs.h       Display glyphs
  NebulaTrust.h        Public CA certificates
  NebulaTheme.h        RGB565 palettes and color blending
  FONT_LICENSE.txt     Font attribution and license
  README.txt           Original installation notes
media/
  preview.jpg          Simulated interface cover
  demo.mp4             Simulated interface video
```

## Development status

Experimental prototype. The firmware has not been verified by a full ESP32 compilation or physical-device test in the environment used to prepare this release. Display configuration, touch calibration, actual frame rate, memory consumption and the current TLS certificate chain require hardware validation. The neural animation indicates waiting, not actual model progress.

## Author

Mykola Shatokhin — embedded C++ project, with AI-assisted development and documentation.

The bundled font attribution is in `NEBULA_AI_v3_2/FONT_LICENSE.txt`. No general open-source license is assigned to the firmware in this package; the author can choose one before public release.