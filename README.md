# ESP32 + OV7670 Live Camera Stream

A WiFi live video streaming project using a bare **ESP32** and **OV7670** camera module.  
Streams **RGB565 color video** to any browser on your local network.

![ESP32 OV7670](https://img.shields.io/badge/ESP32-OV7670-blue) ![Arduino](https://img.shields.io/badge/Arduino-IDE-teal) ![License](https://img.shields.io/badge/license-MIT-green)

---

## Demo

- Live color stream at **15-20 fps** (160×120)
- View from any device on the same WiFi — phone, PC, tablet
- Save snapshots as `.bmp` files directly from the browser
- Switchable between stream mode and snapshot mode

---

## Hardware

| Component | Details |
|---|---|
| ESP32 Dev Module | 35-pin, standard ESP32 (NOT S2/S3) |
| OV7670 | Bare module, no FIFO chip |
| 2× 4.7kΩ resistors | SCCB pull-ups — required |
| Breadboard + jumper wires | |

---

## Wiring

| OV7670 | ESP32 GPIO | Notes |
|---|---|---|
| 3V3 | 3V3 | NOT 5V |
| GND | GND | |
| SIOC | GPIO 27 | + 4.7kΩ to 3.3V |
| SIOD | GPIO 26 | + 4.7kΩ to 3.3V |
| VSYNC | GPIO 25 | |
| HREF | GPIO 23 | |
| PCLK | GPIO 22 | |
| XCLK | GPIO 0 | |
| D7 | GPIO 35 | |
| D6 | GPIO 34 | |
| D5 | GPIO 32 | |
| D4 | GPIO 33 | |
| D3 | GPIO 21 | |
| D2 | GPIO 19 | |
| D1 | GPIO 18 | |
| D0 | GPIO 5 | |
| RESET | 3V3 | Tie HIGH |
| PWDN | GND | Tie LOW |

### Pull-up Resistors (mandatory)

```
3.3V ──┬──────────────┬──
       │              │
     4.7kΩ          4.7kΩ
       │              │
    GPIO 26        GPIO 27
    (SIOD)         (SIOC)
```

---

## Software Setup

### 1. Arduino IDE + Board

- Install Arduino IDE: https://www.arduino.cc/en/software
- Add ESP32 board URL in **File → Preferences → Additional Boards Manager URLs**:
  ```
  https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
  ```
- Go to **Tools → Board → Boards Manager**, search `esp32`, install **"esp32 by Espressif Systems" version `2.0.17`**
  > ⚠️ Use exactly **v2.0.17** — v3.x causes a LEDC clock crash with the camera library

### 2. Board Settings

| Setting | Value |
|---|---|
| Board | ESP32 Dev Module |
| Partition Scheme | Huge APP (3MB No OTA) |
| Upload Speed | 115200 |

### 3. USB Driver

If ESP32 doesn't appear as a COM port, install the driver for your board:
- **CH340** (most cheap clones): https://www.wch-ic.com/downloads/CH341SER_EXE.html
- **CP2102**: https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers

### 4. Install the Camera Library

Download the **bitluni ESP32CameraI2S** library:
```
https://github.com/bitluni/ESP32CameraI2S/archive/refs/heads/master.zip
```

- Extract the ZIP
- **Rename** the folder from `ESP32CameraI2S-master` → `ESP32CameraI2S`
- Move it to your Arduino libraries folder:
  ```
  C:\arduino\libraries\ESP32CameraI2S\
  ```
- Restart Arduino IDE

### 5. Fix the Library (required for arduino-esp32 v2.x)

Open `C:\arduino\libraries\ESP32CameraI2S\XClk.cpp` and **replace the entire file** with [`XClk_fixed.cpp`](XClk_fixed.cpp) from this repo.

This fixes two API changes in ESP-IDF v4+:
- `bit_num` → `duty_resolution`
- Missing `clk_cfg = LEDC_AUTO_CLK`
    
---

## Usage

1. Open `esp32_ov7670_stream.ino` in Arduino IDE
2. Edit the WiFi credentials at the top:
   ```cpp
   const char* WIFI_SSID     = "YOUR_WIFI_NAME";
   const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
   ```
3. Upload to the ESP32
4. Open Serial Monitor at **115200 baud**
5. Wait for the IP address:
   ```
   Open: http://192.168.1.45/
   ```
6. Open that URL in any browser on the same network

### Browser Controls

| Button | Action |
|---|---|
| Stream (fast) | Persistent connection, highest FPS |
| Snapshot mode | Fallback mode, reloads frame repeatedly |
| Save frame | Downloads current frame as `.bmp` |

---

## Resolution Options

Change this one line in the sketch to switch resolution:

```cpp
// In setup():
camera = new OV7670(OV7670::Mode::QQVGA_RGB565, ...);  // 160x120 ~15fps (default)
camera = new OV7670(OV7670::Mode::QVGA_RGB565,  ...);  // 320x240 ~5fps
camera = new OV7670(OV7670::Mode::QQQVGA_RGB565,...);  // 80x60   ~25fps
```

---

## Stream to Python (OpenCV)

```python
import cv2
import urllib.request
import numpy as np

url = 'http://192.168.1.45/frame'  # replace with your ESP32 IP

while True:
    resp = urllib.request.urlopen(url)
    img_array = np.asarray(bytearray(resp.read()), dtype=np.uint8)
    frame = cv2.imdecode(img_array, cv2.IMREAD_COLOR)
    cv2.imshow('ESP32 OV7670', frame)
    if cv2.waitKey(1) == ord('q'):
        break
```

---

## Troubleshooting

| Error | Cause | Fix |
|---|---|---|
| `esp_camera.h: No such file or directory` | Library not installed | See step 4 above |
| `Library install failed: library not valid` | Folder has `-master` suffix | Rename folder, copy manually |
| No COM port in Arduino IDE | USB driver missing | Install CH340 or CP2102 driver |
| `probe device timeout` | Missing pull-up resistors | Add 4.7kΩ on GPIO26 and GPIO27 |
| `Camera probe failed: 0x106` | arduino-esp32 v3.x incompatibility | Downgrade to v2.0.17 |
| `frame buffer malloc failed (0xffffffff)` | Not enough contiguous RAM | Use `CAMERA_FB_IN_DRAM` in config |
| `assert failed: ledc_clk_cfg_to_global_clk` | XClk.cpp uses old API | Apply the XClk.cpp fix |
| Horizontal stripes | YUV bytes misinterpreted as pixels | Use bitluni library (handles RGB565) |
| Black image | Soft reset wiping registers | Use bitluni library |

Full detailed troubleshooting: see [`GUIDE.md`](GUIDE.md)

---

## Files in This Repo

```
esp32-ov7670-stream/
├── esp32_ov7670_stream.ino   Main sketch — upload this
├── XClk_fixed.cpp            Fixed library file — copy to library folder
├── GUIDE.md                  Full step-by-step build guide
└── README.md                 This file
```

---

## Built With

- [bitluni/ESP32CameraI2S](https://github.com/bitluni/ESP32CameraI2S) — Camera + I2S driver
- [espressif/arduino-esp32](https://github.com/espressif/arduino-esp32) — ESP32 Arduino core v2.0.17

---

## License

MIT