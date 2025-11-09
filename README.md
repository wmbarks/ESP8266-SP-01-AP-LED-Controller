\# 💡 ESP8266 WiFi Light Controller – V2.6 Preview Edition



A fully self-contained \*\*Wi-Fi LED controller\*\* for WS2811 light strings, running on the \*\*ESP8266\*\* (AP-only mode).  

This version (V2.6) includes a full web-based control UI, persistent configuration via JSON, and a live browser preview that mirrors the LED effects in real time.



---



\## ✨ Features



\- \*\*Standalone Access Point Mode (AP only)\*\*

&nbsp; - Creates its own Wi-Fi network (`WS2811\_Controller`)

&nbsp; - Accessible from any phone, tablet, or PC — no router required



\- \*\*Full Web UI\*\*

&nbsp; - Three independent \*\*color pickers\*\*

&nbsp; - Live \*\*brightness\*\*, \*\*speed\*\*, and \*\*bulb count\*\* sliders

&nbsp; - \*\*Dropdown effect selection\*\*:  

&nbsp;   - Solid  

&nbsp;   - Twinkle 1 – 3  

&nbsp;   - Chase 1 – 3  

&nbsp;   - Explosion 1 – 3  

&nbsp; - \*\*Dynamic controls\*\*:

&nbsp;   - Chase: width + direction  

&nbsp;   - Explosion: width + count  

&nbsp; - \*\*Live browser preview\*\* that animates continuously as you adjust settings

&nbsp; - \*\*Commit button\*\* applies changes instantly to the LED string



\- \*\*JSON Configuration Persistence\*\*

&nbsp; - All settings (effect, colors, brightness, speed, width, direction, etc.)  

&nbsp;   are saved in SPIFFS (`/config.json`)

&nbsp; - Automatically reloaded after reboot or power cycle



\- \*\*Real LED Control\*\*

&nbsp; - WS2811 LED string connected to \*\*GPIO 2\*\*

&nbsp; - Up to \*\*50 bulbs\*\*

&nbsp; - \*\*RGB color order\*\* (use `NEO\_RGB + NEO\_KHZ800`)

&nbsp; - Smooth brightness and speed scaling



---



\## 🎨 Effect Overview



| Effect | Description |

|:-------|:-------------|

| \*\*Solid\*\* | All bulbs steady in Color 1 |

| \*\*Twinkle 1–3\*\* | Individual bulbs flicker randomly (using 1–3 colors) |

| \*\*Chase 1\*\* | Single-color chase with fading trail |

| \*\*Chase 2\*\* | Two-color alternating chase |

| \*\*Chase 3\*\* | Three-color repeating chase |

| \*\*Explosion 1–3\*\* | Expanding multi-color bursts radiating from random points (wraps at ends) |



---



\## ⚙️ Hardware Requirements



\- \*\*ESP8266\*\* (e.g., NodeMCU v3, Wemos D1 Mini, etc.)

\- \*\*WS2811\*\* LED string (up to 50 pixels)

\- LED data pin → \*\*GPIO 2\*\*

\- Common ground between ESP8266 and LED supply



---



\## 🧩 Software Details



\- \*\*Language:\*\* C++ / Arduino

\- \*\*Libraries:\*\*

&nbsp; - `ESP8266WiFi.h`

&nbsp; - `ESP8266WebServer.h`

&nbsp; - `ArduinoJson.h`

&nbsp; - `FS.h`

&nbsp; - `Adafruit\_NeoPixel.h`

\- \*\*Storage:\*\* SPIFFS

\- \*\*Frequency:\*\* 800 kHz (WS2811 standard)



---



\## 🌐 Usage



1\. Power on the ESP8266.  

2\. Connect to the Wi-Fi network:

SSID: WS2811\_Controller

Password: led12345



css

Copy code

3\. Open a browser and go to:

http://192.168.4.1



pgsql

Copy code

4\. Adjust color pickers, sliders, and effect modes.

5\. Watch the \*\*live preview\*\* update instantly.

6\. Click \*\*Commit Values\*\* to apply to the real LED string.



---



\## 🗄️ JSON Configuration Example



```json

{

"effect": "chase2",

"color1": "#ff0000",

"color2": "#00ff00",

"color3": "#0000ff",

"brightness": 80,

"speed": 50,

"bulbs": 50,

"chaseWidth": 4,

"chaseDir": "forward",

"explosionCount": 2

}

🧰 Development Notes

Built with Arduino IDE 2.x and ESP8266 Core 3.1.2



Default LED order: RGB



All UI and logic contained in a single .ino file



Works fully offline — no internet access required



Ideal for portable or decorative installations (e.g., shows, holiday lighting)



📦 Version History

Version	Date	Highlights

2.6 Preview	2025-11-09	Added live preview, full Twinkle/Chase/Explosion suite, RGB color correction

2.5 Stable	2025-11-05	Explosion effects, width + direction controls

2.4 Baseline	2025-10-30	Verified Solid + Twinkle 1–3; JSON persistence

2.3 Alignment	2025-10-28	Full re-sync with ShowPilot baseline

2.2 Base	2025-10-26	AP-only controller with functional UI



🧑‍💻 Author

William M. Barksdale

Retired U.S. Navy Commander • Software \& Electronics Engineer

📍 Panama City, FL

GitHub: @William-Barksdale

