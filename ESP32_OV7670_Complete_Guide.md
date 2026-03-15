# ESP32 + OV7670 Camera — Complete Build Guide

> Everything you need to rebuild this project from scratch.  
> Compiled from a full debugging session — every failure mode documented.

---

## Table of Contents

1. [Hardware Required](#hardware-required)
2. [Wiring Diagram](#wiring-diagram)
3. [Software Setup](#software-setup)
4. [Library Installation](#library-installation)
5. [Fix the Bitluni Library](#fix-the-bitluni-library)
6. [Final Working Code](#final-working-code)
7. [How to Use](#how-to-use)
8. [Troubleshooting Reference](#troubleshooting-reference)
9. [What Each File Does](#what-each-file-does)
10. [Next Steps / Upgrades](#next-steps--upgrades)

---

## Hardware Required

| Component | Details |
|---|---|
| ESP32 (35-pin) | Standard ESP32 Dev Module — NOT ESP32-S2 or S3 |
| OV7670 | Bare module, no FIFO chip |
| 2x 4.7kΩ resistors | For SCCB (I2C) pull-ups — CRITICAL |
| Breadboard + jumper wires | Good quality wires — bad wires are silent killers |
| USB cable | USB 3.0 port recommended for stable power |

---

## Wiring Diagram

```
OV7670 Pin    ESP32 GPIO    Notes
──────────────────────────────────────────────────────
3V3           3V3           NOT 5V — will kill the camera
GND           GND
SIOC          GPIO 27       SCL — needs 4.7kΩ pull-up to 3.3V
SIOD          GPIO 26       SDA — needs 4.7kΩ pull-up to 3.3V
VSYNC         GPIO 25
HREF          GPIO 23
PCLK          GPIO 22       Pixel clock (input to ESP32)
XCLK          GPIO 0        Clock output FROM ESP32 TO camera
D7            GPIO 35       Data MSB (input-only pin)
D6            GPIO 34       Data    (input-only pin)
D5            GPIO 32
D4            GPIO 33
D3            GPIO 21
D2            GPIO 19
D1            GPIO 18
D0            GPIO 5        Data LSB
RESET         3V3           Tie HIGH permanently
PWDN          GND           Tie LOW permanently
```

### Pull-up Resistors (MANDATORY)

```
3.3V ──┬──────────────┬──
       │              │
     4.7kΩ          4.7kΩ
       │              │
    GPIO 26        GPIO 27
    (SIOD)         (SIOC)
```

Without these resistors the camera will never respond on SCCB.  
The error you get without them: `probe device timeout`.

---

## Software Setup

### Step 1 — Arduino IDE Board URL

1. Open Arduino IDE
2. Go to **File → Preferences**
3. In **Additional Boards Manager URLs** paste:
   ```
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
   ```
4. Click OK

### Step 2 — Install ESP32 Board Support (IMPORTANT: use v2.0.17)

1. Go to **Tools → Board → Boards Manager**
2. Search `esp32`
3. Find **"esp32 by Espressif Systems"**
4. Set version to **`2.0.17`** — do NOT use 3.x (causes LEDC clock crashes)
5. Click Install

### Step 3 — Board Settings

Go to **Tools** and set:

| Setting | Value |
|---|---|
| Board | ESP32 Dev Module |
| Partition Scheme | Huge APP (3MB No OTA) |
| Upload Speed | 115200 |
| Port | whichever COM port your ESP32 is on |

### Step 4 — USB Driver

If your ESP32 doesn't show up as a COM port, install the driver for your board's USB chip:

| Chip | How to identify | Driver URL |
|---|---|---|
| CH340 | Most cheap clones | https://www.wch-ic.com/downloads/CH341SER_EXE.html |
| CP2102 | Small black chip near USB | https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers |

After installing, unplug and replug the ESP32. It should appear in Device Manager under **Ports (COM & LPT)**.

---

## Library Installation

### Library 1 — ESP32CameraI2S (bitluni)

This is the main camera library. It handles all OV7670 register setup and I2S capture.

1. Download ZIP:  
   **https://github.com/bitluni/ESP32CameraI2S/archive/refs/heads/master.zip**

2. Extract the ZIP — you get a folder called `ESP32CameraI2S-master`

3. **Rename** it to `ESP32CameraI2S` (remove the `-master` part — Arduino rejects it otherwise)

4. Move the renamed folder to your Arduino libraries folder:
   ```
   C:\arduino\libraries\ESP32CameraI2S\
   ```
   (or wherever your libraries folder is — check File → Preferences → Sketchbook location)

5. Restart Arduino IDE

---

## Fix the Bitluni Library

**This fix is required.** The library was written for an older arduino-esp32 API.  
Without this fix you get: `assert failed: ledc_clk_cfg_to_global_clk ledc.c:444`

Open this file in Notepad:
```
C:\arduino\libraries\ESP32CameraI2S\XClk.cpp
```

**Replace the entire file contents** with this fixed version:

```cpp
#include "XClk.h"
#include "driver/ledc.h"

bool ClockEnable(int pin, int Hz)
{
    periph_module_enable(PERIPH_LEDC_MODULE);

    ledc_timer_config_t timer_conf;
    timer_conf.duty_resolution = LEDC_TIMER_1_BIT;  // was "bit_num" in old API
    timer_conf.freq_hz = Hz;
    timer_conf.speed_mode = LEDC_HIGH_SPEED_MODE;
    timer_conf.timer_num = LEDC_TIMER_0;
    timer_conf.clk_cfg = LEDC_AUTO_CLK;              // missing in original
    esp_err_t err = ledc_timer_config(&timer_conf);
    if (err != ESP_OK) {
        return false;
    }

    ledc_channel_config_t ch_conf;
    ch_conf.channel = LEDC_CHANNEL_0;
    ch_conf.timer_sel = LEDC_TIMER_0;
    ch_conf.intr_type = LEDC_INTR_DISABLE;
    ch_conf.duty = 1;
    ch_conf.speed_mode = LEDC_HIGH_SPEED_MODE;
    ch_conf.gpio_num = pin;
    ch_conf.hpoint = 0;
    err = ledc_channel_config(&ch_conf);
    if (err != ESP_OK) {
        return false;
    }
    return true;
}

void ClockDisable()
{
    periph_module_disable(PERIPH_LEDC_MODULE);
}
```

Save the file. That's the only change needed.

**What changed and why:**
- `bit_num` → `duty_resolution` (field renamed in ESP-IDF v4+)
- Added `clk_cfg = LEDC_AUTO_CLK` (new required field, missing in original)

---

## Final Working Code

Paste this into Arduino IDE. Change the WiFi credentials at the top.

```cpp
#include "OV7670.h"
#include <WiFi.h>
#include <WebServer.h>
#include "BMP.h"

const char* WIFI_SSID     = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

// Pin definitions — for 35-pin ESP32 board
const int SIOD  = 26;
const int SIOC  = 27;
const int VSYNC = 25;
const int HREF  = 23;
const int XCLK  = 0;
const int PCLK  = 22;
const int D0    = 5;
const int D1    = 18;
const int D2    = 19;
const int D3    = 21;
const int D4    = 33;
const int D5    = 32;
const int D6    = 34;
const int D7    = 35;

OV7670 *camera;
WebServer server(80);
unsigned char bmpHeader[BMP::headerSize];

void handleFrame() {
    camera->oneFrame();
    int dataSize = camera->xres * camera->yres * 2;
    Serial.printf("Frame: %dx%d  %d bytes\n", camera->xres, camera->yres, dataSize);

    WiFiClient client = server.client();
    String http = "HTTP/1.1 200 OK\r\n";
    http += "Content-Type: image/bmp\r\n";
    http += "Content-Length: " + String(BMP::headerSize + dataSize) + "\r\n";
    http += "Cache-Control: no-cache\r\n";
    http += "Access-Control-Allow-Origin: *\r\n\r\n";
    client.print(http);
    client.write(bmpHeader, BMP::headerSize);
    client.write(camera->frame, dataSize);
}

void handleRoot() {
    String html = R"rawhtml(
<!DOCTYPE html><html>
<head>
  <title>ESP32 OV7670</title>
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <style>
    body{margin:0;background:#111;display:flex;flex-direction:column;
         align-items:center;justify-content:center;min-height:100vh;gap:12px;}
    h2{color:#4af;font-family:monospace;margin:0;}
    img{border:2px solid #4af;image-rendering:pixelated;
        width:480px;height:auto;display:block;}
    #fps{color:#fa4;font-family:monospace;font-size:13px;}
    #status{color:#4f4;font-family:monospace;font-size:12px;}
  </style>
</head>
<body>
  <h2>ESP32 OV7670</h2>
  <img id="frame" src="/frame">
  <div id="fps">-- fps</div>
  <div id="status">Loading...</div>
<script>
  const img    = document.getElementById('frame');
  const fpsEl  = document.getElementById('fps');
  const statEl = document.getElementById('status');
  let fc=0, lastT=performance.now();

  function next(){ img.src='/frame?t='+Date.now(); }

  img.onload = function(){
    fc++;
    const now=performance.now();
    if(now-lastT>=1000){ fpsEl.textContent=fc+' fps'; fc=0; lastT=now; }
    statEl.textContent='Live '+img.naturalWidth+'x'+img.naturalHeight;
    next();
  };
  img.onerror = function(){
    statEl.textContent='Error - retrying...';
    statEl.style.color='#f44';
    setTimeout(next, 500);
  };
</script>
</body></html>
)rawhtml";
    server.send(200, "text/html", html);
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n=== ESP32 OV7670 RGB565 Stream ===\n");

    Serial.println("Initializing camera...");
    camera = new OV7670(
        OV7670::Mode::QQVGA_RGB565,
        SIOD, SIOC, VSYNC, HREF,
        XCLK, PCLK,
        D0, D1, D2, D3, D4, D5, D6, D7
    );
    BMP::construct16BitHeader(bmpHeader, camera->xres, camera->yres);
    Serial.printf("Camera ready: %dx%d\n\n", camera->xres, camera->yres);

    Serial.printf("Connecting to: %s\n", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    WiFi.setSleep(false);
    int att=0;
    while(WiFi.status()!=WL_CONNECTED){
        delay(500); Serial.print(".");
        if(++att>40){ Serial.println("\nWiFi failed!"); while(true) delay(1000); }
    }
    Serial.printf("\n\nOpen: http://%s/\n\n", WiFi.localIP().toString().c_str());

    server.on("/",      handleRoot);
    server.on("/frame", handleFrame);
    server.begin();
    Serial.println("Server ready!");
}

void loop() {
    server.handleClient();
}
```

---

## How to Use

1. Wire the hardware as shown in the wiring diagram
2. Install the library and apply the XClk.cpp fix
3. Paste the code, set your WiFi SSID and password
4. Select **ESP32 Dev Module** in Tools → Board
5. Upload
6. Open Serial Monitor at **115200 baud**
7. Wait for the IP address to appear:
   ```
   Open: http://192.168.1.45/
   ```
8. Open that URL in any browser on the same WiFi network
9. You should see a live color video feed

**Works on phone too** — open the IP in Chrome or Safari while on the same WiFi.

---

## Troubleshooting Reference

Every error encountered during this build, with causes and fixes:

---

### `esp_camera.h: No such file or directory`
**Cause:** esp32-camera library not installed.  
**Fix:** Download from https://github.com/espressif/esp32-camera/archive/refs/heads/master.zip  
Extract, rename folder from `esp32-camera-master` to `esp32-camera`, put in libraries folder.

---

### `Library install failed: library not valid`
**Cause:** Arduino rejects ZIP files where the inner folder has `-master` suffix.  
**Fix:** Extract the ZIP manually, rename the folder (remove `-master`), copy to libraries folder manually.

---

### `Could not open COM3 / port doesn't exist`
**Cause:** Wrong COM port selected or USB driver missing.  
**Fix:** Check Device Manager for the correct COM port. Install CH340 or CP2102 driver if no port appears.

---

### `probe device timeout` (I2C)
**Cause:** Missing pull-up resistors on SIOD/SIOC, or wiring issue.  
**Fix:** Add 4.7kΩ resistors from GPIO26 → 3.3V and GPIO27 → 3.3V.

---

### `Camera probe failed: 0x106 (ESP_ERR_NOT_SUPPORTED)`
**Cause 1:** Camera can't be reached on I2C (no clock signal).  
**Cause 2:** Using arduino-esp32 v3.x which has sccb-ng driver issues with OV7670.  
**Fix:** Downgrade arduino-esp32 to **v2.0.17** in Boards Manager.

---

### `cam_hal: cam_dma_config: frame buffer malloc failed` (0xffffffff)
**Cause:** Not enough contiguous RAM — Wire.begin() was called before camera init, fragmenting heap.  
**Fix:** Add `.fb_location = CAMERA_FB_IN_DRAM` to camera config. Don't call Wire.begin() before esp_camera_init().

---

### `FB-SIZE: 15360 != 19200`
**Cause:** OV7670 vertical window registers wrong — camera outputs 160×96 instead of 160×120.  
**Fix:** Write VSTRT=0x03, VSTOP=0x7B, VREF=0x0A to camera registers after init. This is handled automatically by the bitluni library.

---

### `assert failed: ledc_clk_cfg_to_global_clk ledc.c:444`
**Cause:** Bitluni library XClk.cpp uses old ESP-IDF API (`bit_num` field, missing `clk_cfg`).  
**Fix:** Replace `XClk.cpp` contents as shown in the "Fix the Bitluni Library" section above.

---

### Horizontal stripes in image
**Cause:** OV7670 outputs YUV422 (2 bytes/pixel) but code displayed all bytes as grayscale, causing Y and UV bytes to appear as alternating bright/dark rows.  
**Fix:** Use the bitluni library which handles RGB565 output natively, producing correct color images.

---

### Black image / all pixels zero
**Cause 1:** Soft reset (reg 0x12 = 0x80) wiping all registers set by camera library.  
**Cause 2:** Wrong pixel format — data exists but interpretation is wrong.  
**Fix:** Use bitluni library which sets all registers correctly from scratch.

---

### Browser OOM (Out of Memory) crash
**Cause:** JavaScript creating new `ImageData(160,120)` object every frame without freeing old ones, leaking memory until browser crashes.  
**Fix:** Use the BMP approach — browser receives a real `image/bmp` file and displays it with a plain `<img>` tag. Zero JavaScript pixel manipulation.

---

### WiFi connects but browser shows nothing / slow
**Cause:** `WiFi.setSleep(true)` throttles WiFi throughput.  
**Fix:** Add `WiFi.setSleep(false)` after `WiFi.begin()`.

---

## What Each File Does

| File | Purpose |
|---|---|
| `OV7670.h / .cpp` | Camera driver — handles all register setup for RGB565, window sizing, scaling |
| `XClk.h / .cpp` | Generates the XCLK signal the camera needs to operate (uses LEDC peripheral) |
| `I2SCamera.h / .cpp` | Captures pixel data using ESP32's I2S peripheral at full speed |
| `BMP.h / .cpp` | Builds the BMP file header so frames can be served as real image files |
| `SCCB.h / .cpp` | Bit-banged I2C implementation for writing OV7670 registers |

---

## Next Steps / Upgrades

### Higher Resolution
Change `QQVGA_RGB565` to `QVGA_RGB565` for 320×240:
```cpp
camera = new OV7670(OV7670::Mode::QVGA_RGB565, ...);
```

### Save Snapshots
Open `http://[IP]/frame` directly in the browser and use **Save As** to save the `.bmp` file.

### View on Phone
Open `http://[IP]/` in Chrome or Safari while on the same WiFi network. Works on Android and iOS.

### Upgrade Camera
If you want easier setup and better image quality, the **OV2640** module is fully supported by the esp32-camera library with zero manual register fixes, and is drop-in compatible with most ESP32-CAM boards.

### Stream to Python (OpenCV)
```python
import cv2
import urllib.request
import numpy as np

url = 'http://192.168.1.45/frame'  # your ESP32 IP

while True:
    resp = urllib.request.urlopen(url)
    img_array = np.asarray(bytearray(resp.read()), dtype=np.uint8)
    frame = cv2.imdecode(img_array, cv2.IMREAD_COLOR)
    cv2.imshow('ESP32 OV7670', frame)
    if cv2.waitKey(1) == ord('q'):
        break
```

### Add Object Detection
Once you have the OpenCV stream above working, add YOLO or any other detector on the Python side — the ESP32 just streams frames, all processing can happen on a ground station PC.

---

## Quick Reference Card

```
WIFI SSID/PASS  → top of sketch
Library         → ESP32CameraI2S (bitluni, manually installed)
XClk.cpp fix    → duty_resolution + clk_cfg = LEDC_AUTO_CLK
Board           → ESP32 Dev Module
arduino-esp32   → v2.0.17 ONLY (not 3.x)
Baud rate       → 115200
View stream     → http://[IP shown in Serial Monitor]/
Pull-ups        → 4.7kΩ on GPIO26 and GPIO27 to 3.3V
```

---

*Guide written March 2026. Built and tested on ESP32 (35-pin) + OV7670 bare module.*
