#include "OV7670.h"
#include <WiFi.h>
#include <WebServer.h>
#include "BMP.h"

// ============================================================
//  CHANGE THESE
// ============================================================
const char* WIFI_SSID     = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

// ============================================================
//  RESOLUTION — uncomment one
// ============================================================
// OV7670::Mode CAM_MODE = OV7670::Mode::QQQVGA_RGB565; // 80x60   ~25fps
   OV7670::Mode CAM_MODE = OV7670::Mode::QQVGA_RGB565;  // 160x120 ~15fps (default)
// OV7670::Mode CAM_MODE = OV7670::Mode::QVGA_RGB565;   // 320x240 ~5fps

// ============================================================
//  PIN DEFINITIONS — 35-pin ESP32 board
// ============================================================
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
    WiFiClient client = server.client();
    String http = "HTTP/1.1 200 OK\r\n";
    http += "Content-Type: image/bmp\r\n";
    http += "Content-Length: " + String(BMP::headerSize + dataSize) + "\r\n";
    http += "Cache-Control: no-cache\r\n\r\n";
    client.print(http);
    client.write(bmpHeader, BMP::headerSize);
    client.write(camera->frame, dataSize);
}

void handleStream() {
    WiFiClient client = server.client();
    client.println("HTTP/1.1 200 OK");
    client.println("Content-Type: multipart/x-mixed-replace; boundary=--frame");
    client.println("Access-Control-Allow-Origin: *");
    client.println("Connection: keep-alive");
    client.println();

    Serial.println("Stream client connected");
    uint32_t frameCount = 0;
    uint32_t startMs = millis();

    while (client.connected()) {
        camera->oneFrame();
        int dataSize = camera->xres * camera->yres * 2;
        int totalSize = BMP::headerSize + dataSize;
        client.println("----frame");
        client.println("Content-Type: image/bmp");
        client.printf("Content-Length: %d\r\n", totalSize);
        client.println();
        client.write(bmpHeader, BMP::headerSize);
        client.write(camera->frame, dataSize);
        client.println();
        frameCount++;
        if (frameCount % 30 == 0) {
            float fps = frameCount * 1000.0f / (millis() - startMs);
            Serial.printf("Stream: %d frames  %.1f fps\n", frameCount, fps);
        }
    }
    Serial.println("Stream client disconnected");
}

void handleRoot() {
    String html = R"rawhtml(
<!DOCTYPE html><html>
<head>
  <title>ESP32 OV7670</title>
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <style>
    body{margin:0;background:#111;display:flex;flex-direction:column;
         align-items:center;justify-content:center;min-height:100vh;gap:10px;}
    h2{color:#4af;font-family:monospace;margin:0;}
    img{border:2px solid #4af;image-rendering:pixelated;width:480px;height:auto;display:block;}
    .info{font-family:monospace;font-size:12px;color:#888;display:flex;gap:20px;}
    #fps{color:#fa4;}#res{color:#aaa;}#status{color:#4f4;}
    button{background:#4af;color:#000;border:none;padding:8px 18px;
           font-family:monospace;font-size:13px;cursor:pointer;border-radius:4px;}
    button:hover{background:#6cf;}
  </style>
</head>
<body>
  <h2>ESP32 OV7670</h2>
  <div class="info">
    <span id="res">?x?</span>
    <span id="fps">-- fps</span>
    <span id="status">connecting...</span>
  </div>
  <img id="view" src="">
  <div style="display:flex;gap:10px;">
    <button onclick="startStream()">Stream (fast)</button>
    <button onclick="startSnap()">Snapshot mode</button>
    <button onclick="saveFrame()">Save frame</button>
  </div>
<script>
const view=document.getElementById('view');
const fpsEl=document.getElementById('fps');
const resEl=document.getElementById('res');
const statEl=document.getElementById('status');
let fc=0,lastT=performance.now(),snapLoop=null;
function startStream(){
  clearInterval(snapLoop);
  view.src='/stream';
  statEl.textContent='streaming';
  statEl.style.color='#4f4';
}
function startSnap(){
  view.src='';fc=0;lastT=performance.now();
  snapLoop=setInterval(()=>{view.src='/frame?t='+Date.now();},150);
  statEl.textContent='snapshot mode';statEl.style.color='#fa4';
}
function saveFrame(){
  const a=document.createElement('a');
  a.href='/frame?t='+Date.now();
  a.download='esp32_frame_'+Date.now()+'.bmp';
  a.click();
}
view.onload=function(){
  fc++;const now=performance.now();
  if(now-lastT>=1000){fpsEl.textContent=fc+' fps';fc=0;lastT=now;}
  if(view.naturalWidth>0)resEl.textContent=view.naturalWidth+'x'+view.naturalHeight;
};
startStream();
</script>
</body></html>
)rawhtml";
    server.send(200, "text/html", html);
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n=== ESP32 OV7670 Stream ===\n");
    Serial.println("Init camera...");
    camera = new OV7670(
        CAM_MODE,
        SIOD, SIOC, VSYNC, HREF,
        XCLK, PCLK,
        D0, D1, D2, D3, D4, D5, D6, D7
    );
    BMP::construct16BitHeader(bmpHeader, camera->xres, camera->yres);
    Serial.printf("Camera: %dx%d  frame=%d bytes\n\n",
                  camera->xres, camera->yres, camera->xres * camera->yres * 2);
    Serial.printf("Connecting to: %s\n", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    WiFi.setSleep(false);
    int att=0;
    while(WiFi.status()!=WL_CONNECTED){
        delay(500);Serial.print(".");
        if(++att>40){Serial.println("\nWiFi failed!");while(true)delay(1000);}
    }
    Serial.printf("\n\nOpen: http://%s/\n\n", WiFi.localIP().toString().c_str());
    server.on("/",       handleRoot);
    server.on("/frame",  handleFrame);
    server.on("/stream", handleStream);
    server.begin();
    Serial.println("Ready!");
}

void loop() {
    server.handleClient();
}
