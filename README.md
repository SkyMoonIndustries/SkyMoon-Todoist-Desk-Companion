# SkyMoon Todoist Desk Companion 🚀📅

A standalone, ESP32-powered IoT hardware station designed to act as an ambient productivity monitor. It seamlessly integrates the **Todoist API** for task management and **OpenWeatherMap API** for real-time environment sync, combined with a built-in Pomodoro efficiency engine.

This project follows an open-source hardware ethos. Complete firmware blueprints are available here for creators to build their own, while future iterations will feature dedicated PCB production and sleek structural enclosures for turnkey desktop deployment.

## 🧠 Core Architecture & Dynamic Innovations

* **Database-Less Remote Configuration (OTA Config):** Instead of hosting an expensive custom cloud backend to manage device settings, this firmware leverages a dedicated `config` project within the user's Todoist account. By parsing task titles dynamically (e.g., `renk: 4`, `konum: Isparta`, `saat: 3`), users can change UI themes, timezones, and target weather locations remotely from any mobile device without reflashing the ESP32.
* **Double-Buffered Smooth Rendering:** Utilizes the `TFT_eSPI` library along with `TFT_eSprite` canvas configurations to process 8-bit color depths on a 2.8" SPI display, ensuring zero flickering and highly responsive screen transition matrices.
* **Autonomous Pomodoro Engine:** A hardware-level focus/rest timer that runs state machine logic in the background, logging total cumulative work and rest statistics in minutes.

## 🛠️ Hardware Specifications & Pin Mapping

**Core Microcontroller:** ESP32 Development Board  
**Display:** 2.8" SPI TFT Display (ILI9341 or similar using `TFT_eSPI` routing)  

### 🎛️ Tactical Physical Input Matrix
The system utilizes a 6-button tactile array mapped with internal pull-up resistors to drive zero-latency menu navigation:

| Hardware Button | ESP32 GPIO Pin | Functional Action |
| :--- | :--- | :--- |
| **BTN_UP** | `GPIO 32` | Navigate lists upward / Increment Pomodoro minutes |
| **BTN_DOWN** | `GPIO 33` | Navigate lists downward / Decrement Pomodoro minutes |
| **BTN_PROJ** | `GPIO 26` | Forward loop through structural views / Next page |
| **BTN_DONE** | `GPIO 27` | Confirm entry / Trigger Todoist task completion (API Close) |
| **BTN_MODE** | `GPIO 25` | Toggle Auto-Scroll state / Swap Pomodoro Work-Rest interval |
| **BTN_HOME** | `GPIO 14` | Global system interrupt back to Main Launcher view |

## 📸 Prototype Gallery

<p align="center">
  <img src="images/hardware.jpeg" width="85%" title="Breadboard Prototype showing ESP32, TFT Display, and Tactile Buttons" />
</p>

<p align="center">
  <img src="images/menu.jpeg" width="45%" title="Main UI Launcher" />
  <img src="images/settings.jpeg" width="45%" title="Remote Config Parsing (Todoist API)" />
</p>

<p align="center">
  <img src="images/pomodoro.jpeg" width="45%" title="Pomodoro Focus Engine" />
  <img src="images/weather.jpeg" width="45%" title="OpenWeather API Integration" />
</p>

*Note: The hardware is currently in the breadboard validation phase. PCB routing and custom enclosure design will follow in the next iteration.*

## 🔮 Strategic Product Roadmap (Future Milestones)

To transition this Proof-of-Concept into a scalable desktop product, the following feature sprint is actively planned:

- [ ] **Captive Portal / Wi-Fi Manager:** Replace hardcoded credentials with an on-boot captive Wi-Fi network manager, allowing users to safely provision local Wi-Fi SSIDs, Passwords, Todoist Tokens, and Weather API Keys via a secure mobile web page interface.
- [ ] **Auditory Alert Integration (Active Buzzer Module):** Integrate a dedicated piezo buzzer driven via hardware PWM timers to provide physical acoustics alerts when Pomodoro focus blocks expire or task state updates conclude.
- [ ] **Custom PCB Layout Architecture:** Transition the circuit infrastructure from loose breadboard connections onto a highly compact, custom-routed, noise-isolated schematic blueprint ready for automated SMD manufacture.
- [ ] **Industrial Enclosure Design:** Develop a minimalist, ergonomically tilted, 3D-printable or injection-molded chassis to cleanly package the 2.8" screen, buttons, and ESP32 board for a polished consumer tech aesthetic.

## ⚙️ Software Infrastructure & Libraries
* `WiFi.h` & `HTTPClient.h` - Secure JSON data harvesting over SSL/TLS.
* `ArduinoJson.h` - Stream parsing for complex nested Todoist payload structures.
* `LittleFS.h` - Flash memory font assets processing.
* `time.h` - Core NTP server synchronization interface.

---
*Engineered to turn cloud task automation into physical ambient computing.*
