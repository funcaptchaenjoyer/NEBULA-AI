# NEBULA AI

**A pocket-sized AI assistant for the ESP32-2432S028 touchscreen.**

![NEBULA AI interface preview](media/preview.jpg)

![C++](https://img.shields.io/badge/C%2B%2B-embedded-00599C) ![ESP32](https://img.shields.io/badge/Hardware-ESP32-E7352C) ![FreeRTOS](https://img.shields.io/badge/RTOS-FreeRTOS-2E8B57) ![Version](https://img.shields.io/badge/Version-3.2-8B5CF6) ![License](https://img.shields.io/badge/License-MIT-yellow.svg) ![Status](https://img.shields.io/badge/Status-experimental-orange)

## Demo

| Video | Description |
| --- | --- |
| [▶ Hardware demo](https://github.com/funcaptchaenjoyer/NEBULA-AI/blob/main/hardwaredemo.mp4) | Physical ESP32-2432S028 prototype in operation |
| [▶ Product showcase](https://github.com/funcaptchaenjoyer/NEBULA-AI/blob/main/demo.mp4) | v3.2 interface presentation |


[**Watch the interface showcase (MP4)**](https://github.com/funcaptchaenjoyer/NEBULA-AI/blob/main/demo.mp4)

A rendered UI walkthrough of NEBULA AI v3.2, featuring the animated neural core, chat, Wi-Fi, keyboard and all four themes.

## Overview

NEBULA AI brings a conversational AI interface to a 320 × 240 resistive touchscreen using embedded C++, Arduino-ESP32 and Groq's OpenAI-compatible API. A FreeRTOS worker handles HTTPS requests separately from the display loop, allowing the neural-core waiting animation to continue while a response is pending.

## AI model

**OpenAI GPT-OSS 20B** (`openai/gpt-oss-20b`) via Groq's free tier, subject to rate limits and availability. Inference runs in the cloud.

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

5. Verify, upload, and select a Wi-Fi network on the touchscreen. If colors appear inverted on your display, toggle `TFT_INVERT_COLORS` in `Nebula.cpp` (the packaged default is `false`).

**Security:** Never commit your real API key, compiled firmware containing it, or a flash dump. A blank key is intentionally included in the public source. Local chat and Wi-Fi credentials are stored in NVS; do not assume that storage is encrypted. Chat context is sent to Groq for processing.

## Project layout

The updated videos are in the repository root: [demo.mp4](../demo.mp4) and [hardwaredemo.mp4](../hardwaredemo.mp4).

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
  preview.jpg          Interface showcase cover

```

## Hardware validation

Physical ESP32 prototype demonstrated by the author. Comprehensive performance, memory, networking and cross-revision testing remain outside the scope of this demonstration. The neural animation indicates waiting, not actual model progress.

## Author

**Mykola Shatokhin** — creator and maintainer of NEBULA AI.

## License

The original project code is released under the [MIT License](../LICENSE). Third-party components retain their respective licenses. See [FONT_LICENSE.txt](NEBULA_AI_v3_2/FONT_LICENSE.txt) for bundled font attribution.
