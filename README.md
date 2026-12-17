

https://github.com/user-attachments/assets/432eff3f-8d9f-41eb-86ec-de85d58250cc



https://github.com/user-attachments/assets/9c769ef0-3410-4cdf-9416-bb6f37415f1a





https://github.com/user-attachments/assets/b8287e39-6627-479d-a974-a671647884e0

<div align="center">

# NEBULA AI

**A pocket-sized AI assistant for ESP32.**

![C++](https://img.shields.io/badge/C%2B%2B-Embedded-00599C) ![ESP32](https://img.shields.io/badge/Hardware-ESP32-E7352C) ![FreeRTOS](https://img.shields.io/badge/RTOS-FreeRTOS-2E8B57) ![Version](https://img.shields.io/badge/Version-3.2-8B5CF6)

[![NEBULA AI interface showcase — click to watch](nebula_github/media/preview.jpg)](https://github.com/funcaptchaenjoyer/NEBULA-AI/blob/main/demo.mp4)

[**▶ Watch the UI showcase on GitHub**](https://github.com/funcaptchaenjoyer/NEBULA-AI/blob/main/demo.mp4) · [**▶ Hardware demo**](https://github.com/funcaptchaenjoyer/NEBULA-AI/blob/main/hardwaredemo.mp4) · [Firmware](nebula_github/NEBULA_AI_v3_2) · [Installation](#getting-started)

</div>

## UI showcase

| Video | Description |
| --- | --- |
| [▶ Hardware demo](https://github.com/funcaptchaenjoyer/NEBULA-AI/blob/main/hardwaredemo.mp4) | Physical ESP32-2432S028 prototype in operation |
| [▶ Product showcase](https://github.com/funcaptchaenjoyer/NEBULA-AI/blob/main/demo.mp4) | v3.2 interface presentation |


**Hardware demonstration:** recorded on the physical CYD prototype.

Rendered interface walkthrough of v3.2: animated neural core, chat, Wi-Fi, keyboard and four selectable themes.

| Theme | Appearance |
| --- | --- |
| Purple | Signature NEBULA palette (default) |
| Dark | Minimal dark interface |
| Light | Bright interface |
| Green | Cyberpunk-inspired palette |

## Overview

NEBULA AI brings a conversational AI interface to a 320 × 240 resistive touchscreen using embedded C++, Arduino-ESP32 and Groq's OpenAI-compatible API. A FreeRTOS worker handles HTTPS requests separately from the display loop, allowing the neural-core waiting animation to continue while a response is pending.

## Features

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

### Hardware and tools

- ESP32-2432S028 (CYD), 320 × 240 display; display driver and touch calibration depend on board revision
- Arduino IDE and Arduino-ESP32 board package (3.x recommended by the firmware notes)
- TFT_eSPI by Bodmer, XPT2046_Touchscreen by Paul Stoffregen, ArduinoJson 7.x
- 2.4 GHz Wi-Fi and a Groq API key

### Build and upload

1. Clone or download the repository and open [`NEBULA_AI_v3_2.ino`](nebula_github/NEBULA_AI_v3_2/NEBULA_AI_v3_2.ino) in Arduino IDE. Keep the accompanying source and header files in the same sketch folder.
2. Install the dependencies and configure TFT_eSPI's `User_Setup.h` for your exact CYD revision. Enable `LOAD_GLCD`, `LOAD_FONT2` and `LOAD_FONT4`.
3. Select **ESP32 Dev Module** and the board's serial port. For a typical 4 MB CYD, use Huge APP (3 MB No OTA) if necessary.
4. Create a key at [Groq Console](https://console.groq.com/keys) and edit this line locally in `Nebula.cpp`:

   ```cpp
   static const char* const API_KEY = "";
   ```

5. Verify, upload, and select a Wi-Fi network on the touchscreen. If colors appear inverted on your display, toggle `TFT_INVERT_COLORS` in `Nebula.cpp` (the packaged default is `false`).

**Security:** Never commit your real API key, compiled firmware containing it, or a flash dump. A blank key is intentionally included in the public source. Local chat and Wi-Fi credentials are stored in NVS; do not assume that storage is encrypted. Chat context is sent to Groq for processing.

## Project layout

```text
demo.mp4              Updated product showcase
hardwaredemo.mp4      Physical device demonstration
nebula_github/
  NEBULA_AI_v3_2/
    NEBULA_AI_v3_2.ino   Arduino sketch entry
    Nebula.cpp           UI, network and application logic
    NebulaGlyphs.h       Display glyphs
    NebulaTrust.h        Public CA certificates
    NebulaTheme.h        RGB565 palettes and color blending
    FONT_LICENSE.txt     Font attribution and license
    README.txt           Original installation notes
  media/
    preview.jpg          Interface showcase cover
    demo.mp4             Earlier interface showcase video
```

## Hardware validation

**Physical ESP32 prototype demonstrated.** The author has recorded NEBULA AI running on an ESP32-2432S028 touchscreen, including on-device interaction and theme customization. This confirms operation of the demonstrated interface on physical hardware. Comprehensive performance, memory, networking and cross-revision testing remain outside the scope of this demonstration. The neural animation indicates waiting, not actual model progress.

## Author

Mykola Shatokhin — embedded C++ project, with AI-assisted development and documentation.

The bundled font attribution is in [FONT_LICENSE.txt](nebula_github/NEBULA_AI_v3_2/FONT_LICENSE.txt). No general open-source license is assigned to the firmware in this package; the author can choose one before public release.
