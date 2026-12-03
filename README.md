# ESP-NOW WizMote Ultra Firmware
## 1. English
A configurable firmware for expanding the capabilities of compatible WiZ remotes based on the ESP8266 and an HC165-family shift register. Are the remote's nine standard button functions enough? They were not enough for me, at least when using WLED. This firmware adds long-press support and sequential-click modes for all nine buttons, up to 10 clicks per button, providing up to 99 independent functions.
Still not enough? Switch between seven button-function/code banks directly from the remote and independently control up to seven ESP-NOW devices!
[Download the latest firmware](https://github.com/BlackBulletBrony/espnow-wizmote-ultra/releases/latest)
### 1.1 Features
- **Backward compatibility with the original controls:** ON, OFF, Center/Sleep, 1/Upper, 2/Left, 3/Lower, 4/Right, Brightness- and Brightness+.
- **Up to 10 sequential clicks per button**, plus an independent Long mode.
- **Seven persistent code banks**, selected directly from the remote using protected combinations with the brightness buttons. This makes it possible to control different WLED controllers or other ESP-NOW receivers without overlapping button codes.
- **Independent mode configuration for every button in every bank.** One button can support Short/Double/Triple/Long, while another can support only Short and Long.
- **Immediate Long event:** when enabled, the action is performed (the code is sent) as soon as the hold threshold is reached; the firmware does not wait for the button to be released.
- **Continuous Long-repeat while held:** commands are repeated at a configurable interval (400 ms by default). This is useful for changing brightness, speed or intensity in WLED.
- **Concurrent button handling:** all nine physical buttons are scanned independently; a new button press does not have to wait for the current ESP-NOW transmission to finish.
- **Configurable timings and transmission reliability** in one global configuration file.
- **Automatic code allocation:** only enabled modes consume codes. The build is stopped if the configuration requires more codes than the protocol allows.
- **WLED template generation:** `remote.wledN.json` files contain the actual allocated codes, button labels and working default commands.
- **Early wake-key capture:** a GPIO scan runs from the Arduino-ESP8266 core's `initVariant()` hook, before `setup()`, Serial, EEPROM and Wi-Fi initialization. The first detected button state is passed to the regular event scanner.
- **The original one-byte WizMote ESP-NOW format (`0x81`) is preserved.** No changes to the ESP-NOW receiver are required. There is, however, a shared pool of 255 code values (`0..254`) across all enabled button modes and bank technical codes. With the default configuration, 248 values are used by button modes and 7 by bank technical codes.
#### 1.2 Bank selection in more detail

Hold either brightness button (Brightness+ or Brightness-) and press any other button within `BANK_SWITCH_CHORD_WINDOW_MS` to select a button-function/code bank, provided that bank is enabled:

| Secondary button | Selected bank |
|---|---:|
| Center/Sleep | 0 |
| 1/Upper | 1 |
| 2/Left | 2 |
| 3/Lower | 3 |
| 4/Right | 4 |
| ON | 5 |
| OFF | 6 |
If the target bank is disabled, the combination is ignored. Holding Brightness+ and Brightness- together selects the previously selected bank; the order in which the two buttons are pressed does not matter.

Whenever the selected bank actually changes, the remote first sends code `255`. If `BANKn_SEND_TECHNICAL_CODE=1` is enabled in the new bank, that bank's technical code is sent immediately after `255`. Selecting the bank that is already active does not generate a notification.
#### 1.3 Default WLED commands in the generated files
| Button | Default WLED command |
|---|---|
| ON | `{"cmd":{"on":true}}` |
| OFF | `{"cmd":{"on":false}}` |
| Center/Sleep | `{"cmd":{"bri":5}}` — instantly dims brightness to 5 |
| 1/Upper | `!presetFallback`: preset 1, Static effect fallback (`FX=0`) |
| 2/Left | `!presetFallback`: preset 2, Breathe effect fallback (`FX=2`) |
| 3/Lower | `!presetFallback`: preset 3, Fire Flicker effect fallback (`FX=45`) |
| 4/Right | `!presetFallback`: preset 4, Rainbow effect fallback (`FX=8`) |
| Brightness- | `!decBri` — WLED's built-in stepped brightness decrease |
| Brightness+ | `!incBri` — WLED's built-in stepped brightness increase |
WLED 16.0.0's ESP-NOW handler supports `!incBri`, `!decBri` and `!presetFallback`. Fallback commands first try to load the specified preset; if it is unavailable, the specified built-in effect is used. See the implementation in [WLED 16.0.0 `remote.cpp`](https://raw.githubusercontent.com/wled/WLED/v16.0.0/wled00/remote.cpp).

**Sleep Mode limitation:** WLED's built-in WizMote Night Mode is an internal stateful function: it remembers the previous brightness, sets brightness to 5, and restores the stored value when the next native remote command is received. WLED 16.0.0's `remote.json` interface does not provide a direct way to call this internal function. Therefore, the default command is `{"bri":5}`. It dims the lights immediately, but it does **not** remember or automatically restore the previous brightness. Reproducing the exact native Night Mode requires a public WLED command or a change to WLED itself.

Long commands are repeated while the physical button is held. This is convenient for Brightness+/Brightness-, but a repeated `!presetFallback` command may reapply/restart the preset or fallback effect. If this is undesirable, disable Long for the corresponding button in that bank's configuration or change its Long command in `remote.json`.
### 1.4 Project lineage and credits

This project is a further development of the HC165-compatible WizMote firmware published in the [jacepetersen12/wled-wizmote-expanded](https://github.com/jacepetersen12/wled-wizmote-expanded) repository. That repository identifies itself as a fork of [zango-me/wled_wizmote](https://github.com/zango-me/wled_wizmote).
In this project, with the help of ChatGPT, the button scanner and event queues have been substantially redesigned. Independent button-mode settings, seven code banks, code validation/allocation scripts and WLED file generation have also been added. Original attribution is retained.
### 1.5 Requirements
#### 1.5.1 Supported remote

The tested remote uses an **ESP8266EX** controller and an **HC165-family** parallel-in/serial-out shift register to scan the buttons. The marking on the shift register in the tested unit is **`5CAJ3KM`** (HC165 family).

This firmware is **not compatible with the known REV Ritter remote revision that uses a PCA6416A I/O expander**. Other WizMote revisions should be checked separately; the same enclosure does not guarantee identical electronics.
<img width="600" height="600" alt="S5590c93dfaab4980894a825c1d21803dZ" src="https://github.com/user-attachments/assets/9d8137e3-eea9-44fc-bd2b-220a753f6b4c" /> <img width="400" height="350" alt="IXEk8l4VnJf6LIVAOvWNwhuF1vCS3BcCOu4J5rCMBAFOprcK1HCeVTxOsWVgsvfRw5-lywJ2b9JS_bBAjSr1psCUH_uxduppTixubPtb6gOvPLk4tOJ-_h2NCJIRcgyriGPvF8FJ3O6jAhOGKQHDJIl4jqd8NB48MzYUCLHUn_8FLpsotRCP466Apbv0aZ3v" src="https://github.com/user-attachments/assets/600b6d67-125e-42a8-a742-b1cc79a6cfb8" />

I bought this DOMRAEM WLED WiFi remote control on Aliexpress - https://ali.click/jgkos1g
#### 1.5.2 UART adapter for connecting to a PC and flashing

A **UART adapter with 3.3 V logic levels** is required. I used a CH340-based USB-UART adapter:
<img width="600" height="600" alt="H6bb2f58233a046688907b8909dc2e3c1S" src="https://github.com/user-attachments/assets/249a1765-987a-497c-9e04-74f18d7b5e98" />

I bought this adapter on Aliexpress - https://ali.click/3kkos1h
#### 1.5.3 Tested configuration

| Component | Tested configuration |
|---|---|
| Main controller | ESP8266EX |
| SPI flash | 2 MB |
| Crystal frequency | 26 MHz |
| Button shift register | HC165 family; tested marking `5CAJ3KM` |
| USB-UART adapter | CH340-based adapter, 3.3 V logic |
| Receiver | WLED **16.0.0**, ESP-NOW enabled |

Only the configuration listed above has been physically tested. Other remote revisions, shift-register families and WLED versions may behave differently.
#### 1.5.4 Software

Required for building:

- [Visual Studio Code](https://code.visualstudio.com/) with the [PlatformIO IDE extension](https://platformio.org/install/ide?install=vscode), **or** PlatformIO Core CLI.
- Git, if the repository is cloned. Git is not required when downloading the repository as a ZIP archive.
- Internet access during the first build so PlatformIO can download the ESP8266 platform and framework packages.
No separate Python packages are required by the project scripts; they use Python standard-library modules available in the PlatformIO build environment.
#### 1.5.5 Pairing the remote

For example, when using WLED, the current interface and pairing procedure are described in the [official WLED ESP-NOW documentation](https://kno.wled.ge/interfaces/espnow/).
#### 1.5.6 One-byte code limitation

The remote uses only the original WizMote ESP-NOW `0x81` packet format. The button-code field is one byte:

- `0..254`: a shared pool of **255 available values** for all enabled button modes and optional bank technical codes.
- `255`: permanently reserved as the common bank-change marker.

The `0x82` packet format and 16-bit codes are not used. The build is stopped if the active configuration requires more than 255 available codes.
### 1.6 Getting the source

1. Clone the repository or download it as a ZIP archive (**Code → Download ZIP**).
2. Extract the archive to a convenient folder, if you downloaded the ZIP.
3. Open the extracted project folder in Visual Studio Code — the folder containing `platformio.ini` — and wait for the required extensions/dependencies to install or update.

### 1.7 Firmware configuration
#### 1.7.1 Global settings — `include/WizMoteConfig.h`

All global timing, scanning, transmission and queue parameters are kept in this file. Comments next to the settings are written in both English and Russian. These settings are optional; the defaults should be suitable for most common uses of the remote.
| Setting | Default | Description |
|---|---:|---|
| `SEND_LONG_PRESS_ON_THRESHOLD` | `1` | `1`: send Long as soon as the threshold is reached and repeat while held. `0`: send once on release; repeats are disabled. |
| `LONG_PRESS_REPEAT_INTERVAL_MS` | `400` ms | Interval between Long repeats. Used only when immediate Long sending is enabled and Long is enabled for the button in the selected bank. |
| `LONG_PRESS_THRESHOLD` | `600` ms | Hold duration required to recognize Long. |
| `DOUBLE_PRESS_TIME` | `350` ms | Maximum interval for continuing a sequence of clicks. |
| `DEBOUNCE_DELAY` | `50` ms | Minimum accepted duration of a normal button press. The wake button's start time is moved backwards by this value because that button physically powered the remote on. |
| `MULTI_CLICK_OVERFLOW_PAUSE_MS` | `350` ms | Non-blocking pause applied only to a button that has reached its configured maximum click count. Other buttons remain active. |
| `BUTTON_SCAN_INTERVAL_MS` | `10` ms | Normal independent button-scan interval. |
| `HC165_LOAD_PULSE_US` | `5` µs | LOW pulse duration used to latch the HC165 parallel inputs. |
| `HC165_NORMAL_SETTLE_DELAY_US` | `50` µs | HC165 settling delay during normal scanning. |
| `HC165_WAKE_SETTLE_DELAY_US` | `50` µs | Faster settling delay used only for the earliest wake-up sample. |
| `WAKE_CAPTURE_SCAN_WINDOW_US` | `50000` µs | Maximum early `initVariant()` scan window. The hook returns as soon as a button is detected. |
| `FIRST_WIFI_CHANNEL` / `LAST_WIFI_CHANNEL` | `1` / `14` | Wi-Fi channel range used for broadcast transmission. |
| `NORMAL_SWEEP_COUNT` | `11` | Number of full channel sweeps for normal events. |
| `HOLD_SWEEP_COUNT` | `3` | Number of full channel sweeps for Long events and repeats. |
| `ESP_NOW_INTER_PACKET_DELAY_US` | `5000` µs | Delay between ESP-NOW send attempts. |
| `BANK_SWITCH_CHORD_WINDOW_MS` | `600` ms | Maximum interval between pressing a brightness modifier and the bank-selection button. |
| `BUTTON_EVENT_QUEUE_SIZE` | `32` | Capacity of the detected button-event queue. |
| `TX_COMMAND_QUEUE_SIZE` | `32` | Capacity of the ESP-NOW command queue. |
| `EEPROM_CODE_BANK_OFFSET` | `4` | EEPROM address of the active bank. |
| `EEPROM_CODE_BANK_MAGIC_OFFSET` | `5` | Signature byte used to validate the stored active bank. |
| `EEPROM_CODE_BANK_MAGIC` | `0xB7` | Active-bank signature. |
| `EEPROM_PREVIOUS_BANK_OFFSET` | `6` | EEPROM address of the previous bank. |
| `EEPROM_PREVIOUS_BANK_MAGIC_OFFSET` | `7` | Signature byte used to validate the previous bank. |
| `EEPROM_PREVIOUS_BANK_MAGIC` | `0x5D` | Previous-bank signature. |
#### 1.7.2 Bank and per-button settings

There are seven configuration files:

- `include/Bank0Config.h`
- `include/Bank1Config.h`
- `include/Bank2Config.h`
- `include/Bank3Config.h`
- `include/Bank4Config.h`
- `include/Bank5Config.h`
- `include/Bank6Config.h`

The first setting in each file is `BANKn_ENABLED`:
- `1`: the bank exists, can be selected and participates in code allocation.
- `0`: the bank is ignored, its selection shortcut does nothing, and no codes are allocated to it.
`BANKn_SEND_TECHNICAL_CODE` enables or disables an additional unique code sent immediately after the common bank-change marker. This setting is optional, and an enabled technical code consumes one value from the shared pool. The corresponding WLED template entry has an empty command by default, so it does nothing while leaving room for customization.

Each of the nine physical buttons in each bank has two independent settings. For example:
```cpp
#define BANK0_POWER_ON_ENABLE_LONG_PRESS_DETECTION 1
#define BANK0_POWER_ON_MAX_SEQUENTIAL_PRESSES 3
```

`*_ENABLE_LONG_PRESS_DETECTION`:

- `1`: allocate and recognize a separate Long event for this button.
- `0`: do not allocate Long; holding the button is treated as a regular click and can be part of a multi-click sequence.

`*_MAX_SEQUENTIAL_PRESSES` accepts values from `1..10`:
- `1`: Short only.
- `2`: Short and Double.
- `3`: Short, Double and Triple.
- And so on.
- `10`: all ten click-count modes.

Short is always enabled. Long is independent of the maximum click count. Therefore, every button can have its own combination of modes.

The setting suffixes correspond to these physical buttons:
| Setting suffix | Button label |
|---|---|
| `POWER_ON` | ON |
| `POWER_OFF` | OFF |
| `SLEEP` | Center/Sleep |
| `UPPER` | 1/Upper |
| `LEFT` | 2/Left |
| `LOWER` | 3/Lower |
| `RIGHT` | 4/Right |
| `BRIGHTNESS_DOWN` | Brightness- |
| `BRIGHTNESS_UP` | Brightness+ |
#### 1.7.3 Default settings
- Bank `0` is selected by default when EEPROM is blank/uninitialized.
- Banks `0–6` are enabled.
- For every button in banks `0–5`, Long is enabled and the maximum click count is `3` (Short, Double, Triple, Long). In bank `6`, Long is enabled for every button; the maximum click count is `2` for ON, OFF, Brightness- and Brightness+, and `3` for the other five buttons.
- Bank technical codes are enabled in all seven configuration files.
- The previously saved active bank is restored after each wake-up, provided it is still enabled.
- The previous bank is stored for the Brightness Up + Brightness Down shortcut. Until a previous bank has been saved, this shortcut does nothing.
#### 1.7.4 Click counting, Long and overflow pause
- Single/multiple-click sequences are finalized according to `DOUBLE_PRESS_TIME`.
- When a button reaches its configured maximum click count, the corresponding code is sent immediately after the last click is released; the firmware does not wait for additional unsupported clicks.
- After that, only this physical button enters its own `MULTI_CLICK_OVERFLOW_PAUSE_MS` cooldown. Presses during the cooldown are ignored for this button; all other buttons continue to be scanned.
- If Long is enabled for a button, it is recognized after `LONG_PRESS_THRESHOLD`.
- With `SEND_LONG_PRESS_ON_THRESHOLD=1`, the first Long code is sent immediately, and a new logical Long command is repeated every `LONG_PRESS_REPEAT_INTERVAL_MS` while the button remains held.
- With `SEND_LONG_PRESS_ON_THRESHOLD=0`, Long is sent once on release and repeat transmission is disabled.
Each button has independent state and an event queue. ESP-NOW transmission does not pause physical button scanning. The `successful`/`failed` counters show ESP-NOW send status, but do not confirm that WLED received the packet and executed the command.
If bank 0 is enabled, its nine original single-click codes remain unchanged for backward compatibility:
| Button | Fixed code |
|---|---:|
| OFF | 1 |
| ON | 3 |
| 2/Left | 5 |
| 1/Upper | 12 |
| 4/Right | 19 |
| 3/Lower | 26 |
| Brightness+ | 33 |
| Brightness- | 35 |
| Center/Sleep | 37 |
All other button modes and bank technical codes are allocated dynamically. The allocator processes enabled banks in ascending order; within each bank, buttons are processed in this order: ON, OFF, Center/Sleep, 1/Upper, 2/Left, 3/Lower, 4/Right, Brightness-, Brightness+. For each button, Short and the available Double/Triple/... modes up to the configured maximum are allocated first, followed by Long if enabled. A bank's technical code is allocated before that bank's button modes.
The build table is the authoritative source for the current mapping: changing settings can change dynamically allocated codes.
### 1.8 Build

The project uses the PlatformIO environment `esp_wroom_02` for the ESP8266-based remote.

1. If necessary, change `include/WizMoteConfig.h` and `include/BankNConfig.h` before building, as described above.
2. Run the build in the PlatformIO terminal:

   ```bash
   pio run -e esp_wroom_02
   ```

   Alternatively, use the PlatformIO **Build** action in VS Code.
3. **Carefully review the code-allocation tables in the build console.** Check every enabled bank and every button mode. The table shows the mapping between physical buttons/modes and the transmitted codes. Do not assume a code will remain the same after changing bank settings.
<img width="484" height="895" alt="Code_2026-11-28_12-20-31" src="https://github.com/user-attachments/assets/754c178c-28d3-4365-9057-b402182603d9" />
4. After a successful build, the POST script creates or updates `remote.wledN.json` in the project root for every enabled bank. Files for disabled banks are removed.

The resulting firmware image is located here:

```text
.pio/build/esp_wroom_02/firmware.bin
```
The PRE script validates the bank/button configuration, allocates codes and creates `include/WizMoteCodeMap.h`. The POST script generates WLED templates only after the firmware binary has been created successfully. If the build fails, do not assume that existing `remote.wledN.json` files match the failed configuration.

The build-tool tests use only Python's standard library. Run them from the project root:

```bash
python -m unittest discover -s tests -v
```

They cover bank/button configuration validation, legacy code compatibility, code uniqueness and overflow protection, generated C++ code-map output, and WLED JSON template generation/default commands. These are host-side tests; they do not emulate the ESP8266, physical button scanning or over-the-air ESP-NOW delivery.
### 1.9 Connecting UART to the remote

The tested remote exposes pads labelled `EN`, `3.3V`, `IO0`, `GND`, `RX` and `TX`. Connect the UART adapter as follows:
| Remote pad | USB-UART adapter / connection | Purpose |
|---|---|---|
| `3.3V` | 3.3 V output or a suitable regulated 3.3 V supply | Remote power. **Never apply 5 V.** |
| `GND` | GND | Common ground |
| `RX` | Adapter `TX` | UART data into the remote |
| `TX` | Adapter `RX` | UART data out of the remote |
| `IO0` | GND only while entering the serial bootloader | ESP8266 boot-mode selection |
| `EN` | 3.3 V / logic HIGH | Chip enable; it must be HIGH for normal operation |
For serial programming, `IO0` must be LOW when the ESP8266 enters its bootloader.

Do not connect a 5 V UART signal to the ESP8266. If the adapter's 3.3 V output cannot provide stable power, use a suitable regulated 3.3 V supply and connect the grounds. Do not leave batteries in the remote while powering it from the adapter unless the circuit prevents reverse current.
### 1.10 Backing up the original firmware

Before flashing a new version, make sure to save a full dump of the remote's original SPI flash. This will allow you to restore the factory firmware and other data if you need to return the remote to its original state. The tested remote has 2 MB of flash.

This can be done, for example, using esptool from Python:
Connect `IO0` to `GND` to enter the ESP8266 serial bootloader mode, briefly connect `EN` to `GND`, then release `EN` while keeping `IO0` connected to `GND`. Replace `COM6` with the COM port used by your adapter, then run:

```bash
python -m esptool --chip esp8266 --port COM6 --baud 115200 --before no-reset --after no-reset read-flash 0 0x200000 wizmote_original_firmware.bin
```
The command reads all 2 MB of flash starting at address `0` and saves the dump to `wizmote_original_firmware.bin`. Reading may fail due to an unstable connection; simply repeat the command several times until it succeeds. Keep this backup in a safe place outside the project folder. The `read-flash` command is described in the [official Espressif documentation](https://docs.espressif.com/projects/esptool/en/latest/esp8266/esptool/basic-commands.html#read-flash-contents-read-flash).
### 1.11 Flashing the remote

After building the project and creating a backup of the original flash, flash `firmware.bin` using any method suitable for your adapter and remote. For manual flashing with esptool, follow the [official Espressif documentation for ESP8266](https://docs.espressif.com/projects/esptool/en/latest/esp8266/).
After flashing the remote, disconnect `IO0` and briefly connect `EN` to `GND` to restart the remote in normal mode. You can then check that it is working without fully disconnecting the UART adapter.
### 1.12 WLED integration

The remote can send the same ESP-NOW protocol to other compatible receivers, but the automatically generated JSON templates are intended for WLED's `remote.json` feature.

After a successful build, the project root contains `remote.wled0.json`, `remote.wled1.json`, etc. for enabled banks. Each file contains the actual codes and button labels for that bank, including an optional technical code and the final bank-change marker entry `255`.
All allocated modes (Short/Double/Triple/.../Long) for one physical button use that button's default command. Therefore, the template already contains working commands immediately after the build; to customize it, only the `cmd` values need to be changed.

For a WLED controller assigned to bank `N`:
1. Take `remote.wledN.json` from the project root.
2. Change its commands (`cmd`) as needed.
3. Rename or copy the file to **`remote.json`** (WLED reads `/remote.json`).
4. Upload the file to WLED's filesystem using **`http://<wled-ip>/edit`**.
5. Keep a backup of the customized `remote.json` before the next build; generated templates are overwritten after a successful build.
Each WLED controller can use the template for the bank assigned to it. The remote transmits codes only for the currently selected bank, so other controllers with templates for different banks will not execute those commands.
#### 1.12.1 Custom command examples

Load preset 5:

```json
"123": { "label": "ON - Double", "cmd": {"ps": 5} }
```

Cycle through presets 100 to 133:

```json
"124": { "label": "ON - Long", "cmd": "P1=100&P2=133&PL=~" }
```

Set brightness to 128:

```json
"125": { "label": "Center/Sleep - Short", "cmd": {"bri": 128} }
```
The WLED JSON API supports state objects with parameters such as `on`, `bri`, `ps`, `nl` and others; see the [official JSON API documentation](https://kno.wled.ge/interfaces/json-api/). The remote command parser also accepts HTTP API command strings in the `cmd` parameter.
### 1.13 Wake-up behaviour and limitations

The Arduino-ESP8266 core provides a weak `initVariant()` hook that is called after basic hardware initialization but before the sketch's `setup()`. The firmware overrides this hook and performs an early raw GPIO scan there — before Serial, EEPROM, Wi-Fi and the project's normal initialization. The scan runs for no more than 50 ms, captures the first non-zero HC165 button mask and passes it to the regular event scanner.
The early sample uses a 50 µs settling delay after the LOAD pulse; normal button scanning retains its separate 50 µs settling delay. The regular scanner moves the captured press start time backwards by `DEBOUNCE_DELAY`, so a release during the remaining initialization can still produce a normal button event.
There is a hardware limitation that cannot be eliminated by firmware alone: a press that ends **before the early `initVariant()` scan reaches the HC165 inputs** cannot be recovered in software. Capturing such a pulse requires hardware press latching or a circuit that holds the signal until the controller is ready. This change moves the first application-level sample earlier, but it cannot eliminate the ESP8266 boot time itself.
For very short wake-up presses, holding the button until the remote starts is more reliable. The original hook is described in the [Arduino-ESP8266 core startup code](https://github.com/esp8266/Arduino/blob/master/cores/esp8266/core_esp8266_main.cpp).

**Sleep-timeout experiment (disabled):** Attempts were made to add a configurable inactivity timeout, including dynamic adjustment with ON/OFF button combinations and forced sleep. These changes did not produce reliable operation on the tested remote. The experimental controller, settings, validation script and related diagnostics are retained for reference but are disabled and do not participate in the build.
### 1.14 References
- [WLED ESP-NOW documentation](https://kno.wled.ge/interfaces/espnow/)
- [WLED JSON API documentation](https://kno.wled.ge/interfaces/json-api/)
- [WLED 16.0.0 ESP-NOW receiver source](https://raw.githubusercontent.com/wled/WLED/v16.0.0/wled00/remote.cpp)
- [PlatformIO installation](https://docs.platformio.org/en/latest/core/installation/)
- [Espressif esptool — ESP8266 flashing guide](https://docs.espressif.com/projects/esptool/en/latest/esp8266/esptool/flashing-firmware.html)
- [Earlier HC165-compatible WizMote derivative](https://github.com/jacepetersen12/wled-wizmote-expanded)
- [Earlier WizMote firmware](https://github.com/zango-me/wled_wizmote)
---
## 2. Русский

**Прошивка ESP-NOW WizMote Ultra**
Настраиваемая прошивка для расширения возможностей совместимых пультов WiZ на базе ESP8266 с регистром сдвига семейства HC165. Вам мало стандартных 9 функций 9 кнопок пульта? Мне мало для WLED.
Прошивка добавляет поддержку долгих нажатий кнопок, а также режимы последовательных кликов всех 9 кнопок вплоть до 10-кратных нажатий, что даёт 99 независмых функций! Всё равно мало? Тогда прошивка позволяет переключаться между семью наборами функций/кодов кнопок, позволяя независимо управлять до 7 устройствами с поддержкой ESP-NOW!
[Скачать последнюю прошивку](https://github.com/BlackBulletBrony/espnow-wizmote-ultra/releases/latest)
### 2.1 Возможности
- **Обратная совместимость с базовыми функциями:** ON, OFF, Center/Sleep, 1/Upper, 2/Left, 3/Lower, 4/Right, Brightness- и Brightness+.
- **До 10 последовательных нажатий каждой кнопки** плюс независимый режим Long.
- **Семь сохраняемых наборов кодов**, переключаемых прямо с пульта защищёнными комбинациями через кнопки яркости. Это позволяет управлять разными контроллерами WLED или другими ESP-NOW-приёмниками без пересечения назначенных кодов.
- **Независимая настройка режимов каждой кнопки в каждом наборе.** Одна кнопка может поддерживать Short/Double/Triple/Long, другая — только Short и Long.
- **Немедленная отправка Long:** при включённой настройке функция выполняется (код отправляется) сразу после достижения порога, не дожидаясь отпускания кнопки.
- **Бесконечный повтор Long при удержании:** команды повторяются с настраиваемым интервалом (по умолчанию 400 мс), что удобно использовать для изменения яркости, скорости или интенсивности в WLED.
- **Одновременная обработка кнопок:** все девять физических кнопок опрашиваются независимо; новое нажатие не должно ждать завершения текущей передачи ESP-NOW.
- **Настраиваемые тайминги и надёжность передачи** в одном глобальном файле.
- **Автоматическое распределение кодов:** только включённые режимы занимают коды. Сборка блокируется, если конфигурации требуется больше кодов, чем допускает протокол.
- **Генерация шаблонов WLED:** `remote.wledN.json` содержит реальные назначенные коды, подписи кнопок и рабочие команды по умолчанию.
- **Ранний захват кнопки пробуждения:** опрос GPIO выполняется в хуке `initVariant()` ядра Arduino-ESP8266, до `setup()`, Serial, EEPROM и Wi-Fi; первое обнаруженное состояние передаётся обычному сканеру событий.
- **Сохранён исходный однобайтовый формат ESP-NOW WizMote (`0x81`).** Модификация ESP-NOW приёмника не требуется. При этом имеется общий пул из 255 значений кодов (`0..254`) для всех включённых режимов кнопок и технических кодов наборов. В конфигурации по умолчанию 248 значений используются режимами кнопок и 7 — техническими кодами наборов.
#### 2.2 Подробнее про выбор набора

Удерживайте одну любую кнопку яркости (Brightness+ или Brightness-) и нажмите любую другую кнопку (в течение `BANK_SWITCH_CHORD_WINDOW_MS`) для выбора набора функций/кодов кнопок (если они включены):

| Вторая кнопка | Выбранный набор |
|---|---:|
| Center/Sleep | 0 |
| 1/Upper | 1 |
| 2/Left | 2 |
| 3/Lower | 3 |
| 4/Right | 4 |
| ON | 5 |
| OFF | 6 |
Если целевой набор отключён, комбинация игнорируется. Одновременное удержание Brightness+ и Brightness- выбирает предыдущий набор (порядок нажатия не важен).

При каждой фактической смене набора пульт сначала отправляет код `255`. Если в новом наборе `BANKn_SEND_TECHNICAL_CODE=1`, сразу после `255` отправляется технический код этого набора. Повторный выбор уже активного набора не создаёт уведомление.
#### 2.3 Команды по умолчанию в сгенерированных файлах для WLED
| Кнопка | Команда WLED по умолчанию |
|---|---|
| ON | `{"cmd":{"on":true}}` |
| OFF | `{"cmd":{"on":false}}` |
| Center/Sleep | `{"cmd":{"bri":5}}` — мгновенное снижение яркости до 5 |
| 1/Upper | `!presetFallback`: пресет 1, резервный эффект Static (`FX=0`) |
| 2/Left | `!presetFallback`: пресет 2, резервный эффект Breathe (`FX=2`) |
| 3/Lower | `!presetFallback`: пресет 3, резервный эффект Fire Flicker (`FX=45`) |
| 4/Right | `!presetFallback`: пресет 4, резервный эффект Rainbow (`FX=8`) |
| Brightness- | `!decBri` — встроенное ступенчатое уменьшение яркости WLED |
| Brightness+ | `!incBri` — встроенное ступенчатое увеличение яркости WLED |
Обработчик ESP-NOW WLED 16.0.0 поддерживает `!incBri`, `!decBri` и `!presetFallback`. Команды fallback сначала пытаются загрузить указанный пресет; если его нет, используется заданный встроенный эффект. Реализация: [WLED 16.0.0 `remote.cpp`](https://raw.githubusercontent.com/wled/WLED/v16.0.0/wled00/remote.cpp).

**Ограничение Sleep Mode:** встроенный Night Mode WizMote в WLED — внутренняя функция с состоянием: она запоминает прежнюю яркость, устанавливает 5 и восстанавливает сохранённое значение при следующей штатной команде пульта. Интерфейс `remote.json` WLED 16.0.0 не предоставляет прямого вызова этой внутренней функции. Поэтому команда по умолчанию — `{"bri":5}`. Она мгновенно приглушает свет, но **не запоминает и автоматически не восстанавливает прежнюю яркость**. Для точного повторения штатного Night Mode нужна публичная команда WLED или изменение кода самого WLED.

Long-команды повторяются, пока физическая кнопка удерживается. Это удобно для Brightness+/Brightness-, но повторный `!presetFallback` может повторно применить/перезапустить пресет или резервный эффект. Если такое поведение нежелательно, отключите Long для соответствующей кнопки в конфигурации набора или измените её Long-команду в `remote.json`.
### 2.4 Происхождение проекта и авторство

Проект является дальнейшим развитием прошивки WizMote с поддержкой HC165, опубликованной в репозитории [jacepetersen12/wled-wizmote-expanded](https://github.com/jacepetersen12/wled-wizmote-expanded). В самом репозитории указано, что он является форком [zango-me/wled_wizmote](https://github.com/zango-me/wled_wizmote).
В текущем проекте с помощью ChatGPT существенно переработаны опрос кнопок и очереди событий, добавлены независимые настройки режимов, семь наборов кодов, скрипты проверки/распределения кодов и генерация файлов WLED. Исходная атрибуция сохранена.
### 2.5 Требования
#### 2.5.1 Поддерживаемый пульт

Проверенный пульт использует контроллер **ESP8266EX** и регистр параллельного ввода/последовательного вывода семейства **HC165** для опроса кнопок. Маркировка регистра на проверенном экземпляре — **`5CAJ3KM`** (семейство HC165).
Прошивка **не совместима с известной ревизией пульта REV Ritter, в которой используется расширитель ввода-вывода PCA6416A**. Другие ревизии WizMote нужно проверять отдельно: одинаковый корпус не гарантирует одинаковую электронику.
<img width="600" height="600" alt="S5590c93dfaab4980894a825c1d21803dZ" src="https://github.com/user-attachments/assets/9d8137e3-eea9-44fc-bd2b-220a753f6b4c" /> <img width="400" height="350" alt="IXEk8l4VnJf6LIVAOvWNwhuF1vCS3BcCOu4J5rCMBAFOprcK1HCeVTxOsWVgsvfRw5-lywJ2b9JS_bBAjSr1psCUH_uxduppTixubPtb6gOvPLk4tOJ-_h2NCJIRcgyriGPvF8FJ3O6jAhOGKQHDJIl4jqd8NB48MzYUCLHUn_8FLpsotRCP466Apbv0aZ3v" src="https://github.com/user-attachments/assets/600b6d67-125e-42a8-a742-b1cc79a6cfb8" />

Я купил такой DOMRAEM WLED WiFi пульт на Aliexpress - https://ali.click/jgkos1g
#### 2.5.2 UART-адаптер для подключения к ПК и прошивке

Необходим **UART-адаптер с логическими уровнями 3,3 В**. Я использовал такой USB-UART адаптер CH340:
<img width="600" height="600" alt="H6bb2f58233a046688907b8909dc2e3c1S" src="https://github.com/user-attachments/assets/249a1765-987a-497c-9e04-74f18d7b5e98" />

Я купил такой адаптер на Aliexpress - https://ali.click/3kkos1h
#### 2.5.3 Проверенная конфигурация

| Компонент | Проверенная конфигурация |
|---|---|
| Основной контроллер | ESP8266EX |
| SPI Flash | 2 МБ |
| Частота кварца | 26 МГц |
| Регистр кнопок | Семейство HC165; маркировка проверенного экземпляра `5CAJ3KM` |
| USB-UART адаптер | Адаптер на CH340, логические уровни 3,3 В |
| Приёмник | WLED **16.0.0**, включён ESP-NOW |

Физически проверена только указанная конфигурация. Другие ревизии пульта, семейства регистров и версии WLED могут работать иначе.
#### 2.5.4 ПО для сборки:

- [Visual Studio Code](https://code.visualstudio.com/) с расширением [PlatformIO IDE](https://platformio.org/install/ide?install=vscode) **или** PlatformIO Core CLI.
- Git, если репозиторий клонируется. При скачивании ZIP Git не требуется.
- Интернет при первой сборке, чтобы PlatformIO загрузил платформу ESP8266 и пакеты фреймворка.

Отдельные Python-пакеты для скриптов проекта не нужны: используются модули стандартной библиотеки Python, доступные в окружении сборки PlatformIO.
#### 2.5.5 Сопряжение пульта

Например, для WLED: актуальные пункты интерфейса и порядок сопряжения описаны в [официальной документации WLED ESP-NOW](https://kno.wled.ge/interfaces/espnow/).
#### 2.5.6 Ограничение однобайтового кода

Пульт использует только исходный формат ESP-NOW WizMote `0x81`. Поле кода кнопки занимает один байт:

- `0..254`: общий пул из **255 доступных значений** для всех включённых режимов кнопок и необязательных технических кодов наборов.
- `255`: навсегда зарезервирован под общий маркер смены набора.

Формат пакетов `0x82` или 16-битные коды не используются. Сборка блокируется, если активная конфигурация требует более 255 доступных кодов.
### 2.6 Получение исходников

1. Склонируйте текущий репозиторий или скачайте его в ZIP архиве (**Code → Download ZIP**)
2. Распакуйте архив в удобный каталог.
3. Откройте в Visual Studio Code распакованный каталог проекта, в котором находится `platformio.ini`, дождитесь установки/обновления всех необходимых расширений.

### 2.7 Настройки прошивки
#### 2.7.1 Глобальные настройки — `include/WizMoteConfig.h`

Все общие тайминги, параметры сканирования, передачи и очередей находятся в этом файле. Комментарии рядом с настройками написаны на английском и русском языках. Эти настройки являются не обязательными, настройки по умолчанию подойдут для наиболее широко использования пульта.
| Настройка | По умолчанию | Назначение |
|---|---:|---|
| `SEND_LONG_PRESS_ON_THRESHOLD` | `1` | `1`: отправлять Long сразу после порога и повторять при удержании. `0`: отправить один раз при отпускании; повторы отключены. |
| `LONG_PRESS_REPEAT_INTERVAL_MS` | `400` мс | Интервал повторения Long. Используется только при немедленной отправке Long и включённом Long у конкретной кнопки выбранного набора. |
| `LONG_PRESS_THRESHOLD` | `600` мс | Время удержания для распознавания Long. |
| `DOUBLE_PRESS_TIME` | `350` мс | Максимальный интервал для продолжения последовательности кликов. |
| `DEBOUNCE_DELAY` | `50` мс | Минимальная длительность обычного нажатия. Для кнопки пробуждения время программно сдвигается назад на это значение, поскольку она физически включила пульт. |
| `MULTI_CLICK_OVERFLOW_PAUSE_MS` | `350` мс | Неблокирующая пауза только для той кнопки, которая достигла настроенного максимума кликов. Остальные кнопки продолжают работать. |
| `BUTTON_SCAN_INTERVAL_MS` | `10` мс | Интервал обычного независимого опроса кнопок. |
| `HC165_LOAD_PULSE_US` | `5` мкс | Длительность импульса LOW для фиксации параллельных входов HC165. |
| `HC165_NORMAL_SETTLE_DELAY_US` | `50` мкс | Задержка стабилизации HC165 при обычном опросе. |
| `HC165_WAKE_SETTLE_DELAY_US` | `50` мкс | Ускоренная стабилизация только для самого раннего чтения при пробуждении. |
| `WAKE_CAPTURE_SCAN_WINDOW_US` | `50000` мкс | Максимальное окно раннего опроса `initVariant()`. Хук возвращается сразу после обнаружения кнопки. |
| `FIRST_WIFI_CHANNEL` / `LAST_WIFI_CHANNEL` | `1` / `14` | Диапазон Wi-Fi-каналов для широковещательной отправки. |
| `NORMAL_SWEEP_COUNT` | `11` | Полных проходов по каналам для обычных событий. |
| `HOLD_SWEEP_COUNT` | `3` | Полных проходов по каналам для Long и его повторов. |
| `ESP_NOW_INTER_PACKET_DELAY_US` | `5000` мкс | Задержка между попытками отправки ESP-NOW. |
| `BANK_SWITCH_CHORD_WINDOW_MS` | `600` мс | Максимальный интервал между нажатием кнопки-модификатора яркости и кнопки выбора набора. |
| `BUTTON_EVENT_QUEUE_SIZE` | `32` | Вместимость очереди обнаруженных событий кнопок. |
| `TX_COMMAND_QUEUE_SIZE` | `32` | Вместимость очереди команд ESP-NOW. |
| `EEPROM_CODE_BANK_OFFSET` | `4` | Адрес активного набора в EEPROM. |
| `EEPROM_CODE_BANK_MAGIC_OFFSET` | `5` | Байтовая сигнатура проверки сохранённого активного набора. |
| `EEPROM_CODE_BANK_MAGIC` | `0xB7` | Сигнатура активного набора. |
| `EEPROM_PREVIOUS_BANK_OFFSET` | `6` | Адрес предыдущего набора в EEPROM. |
| `EEPROM_PREVIOUS_BANK_MAGIC_OFFSET` | `7` | Байтовая сигнатура проверки предыдущего набора. |
| `EEPROM_PREVIOUS_BANK_MAGIC` | `0x5D` | Сигнатура предыдущего набора. |
#### 2.7.2 Настройки наборов и отдельных кнопок

Семь файлов конфигурации:

- `include/Bank0Config.h`
- `include/Bank1Config.h`
- `include/Bank2Config.h`
- `include/Bank3Config.h`
- `include/Bank4Config.h`
- `include/Bank5Config.h`
- `include/Bank6Config.h`

Первая настройка в каждом файле — `BANKn_ENABLED`:
- `1`: набор существует, его можно выбрать, и он участвует в распределении кодов.
- `0`: набор игнорируется, комбинация его выбора не работает, коды для него не выделяются.
`BANKn_SEND_TECHNICAL_CODE` включает или отключает дополнительный уникальный код, который отправляется сразу после общего маркера смены набора. Это необязательная настройка, и включённый технический код занимает одно значение из общего пула. В соответствующем шаблоне WLED для него по умолчанию задана пустая команда, поэтому он ничего не меняет, но оставляет простор для творчества.

Для каждой из девяти физических кнопок в каждом наборе есть две независимые настройки. Например:
```cpp
#define BANK0_POWER_ON_ENABLE_LONG_PRESS_DETECTION 1
#define BANK0_POWER_ON_MAX_SEQUENTIAL_PRESSES 3
```

`*_ENABLE_LONG_PRESS_DETECTION`:

- `1`: выделить и распознавать отдельное событие Long для этой кнопки.
- `0`: не выделять Long; длительное удержание трактуется как обычный клик и может участвовать в последовательности кликов.

`*_MAX_SEQUENTIAL_PRESSES` принимает значения `1..10`:
- `1`: только Short.
- `2`: Short и Double.
- `3`: Short, Double и Triple.
- и т.д.
- `10`: все десять режимов количества кликов.

Short всегда включён. Настройка Long независима от максимума кликов. Поэтому у каждой кнопки может быть свой набор режимов.

Суффиксы настроек соответствуют физическим кнопкам:
| Суффикс настройки | Название кнопки |
|---|---|
| `POWER_ON` | ON |
| `POWER_OFF` | OFF |
| `SLEEP` | Center/Sleep |
| `UPPER` | 1/Upper |
| `LEFT` | 2/Left |
| `LOWER` | 3/Lower |
| `RIGHT` | 4/Right |
| `BRIGHTNESS_DOWN` | Brightness- |
| `BRIGHTNESS_UP` | Brightness+ |
#### 2.7.3 Настройки по умолчанию
- При пустой/неинициализированной EEPROM по умолчанию выбирается набор `0`.
- Наборы `0–6` включены.
- Для каждой кнопки наборов `0–5` включён Long, а максимальное число кликов равно `3` (Short, Double, Triple, Long). В наборе `6` Long включён для всех кнопок; максимальное число кликов равно `2` для ON, OFF, Brightness- и Brightness+, и `3` для остальных пяти кнопок.
- Технические коды наборов включены во всех семи конфигурационных файлах.
- Ранее сохранённый активный набор восстанавливается после каждого пробуждения, если он всё ещё включён.
- Предыдущий набор сохраняется для комбинации Brightness Up + Brightness Down. Пока предыдущий набор не был сохранён, комбинация ничего не делает.
#### 2.7.4 Подсчёт кликов, Long и пауза после максимума
- Одиночные/множественные последовательности завершаются с учётом `DOUBLE_PRESS_TIME`.
- Если кнопка достигает настроенного максимума кликов, соответствующий код отправляется сразу после отпускания последнего клика; прошивка не ждёт дополнительных неподдерживаемых нажатий.
- После этого только данная кнопка входит в собственную паузу `MULTI_CLICK_OVERFLOW_PAUSE_MS`. Нажатия этой кнопки во время паузы игнорируются, остальные кнопки продолжают опрашиваться.
- Если Long включён для кнопки, он определяется после `LONG_PRESS_THRESHOLD`.
- При `SEND_LONG_PRESS_ON_THRESHOLD=1` первый Long-код отправляется сразу, а новая логическая команда Long повторяется каждые `LONG_PRESS_REPEAT_INTERVAL_MS`, пока кнопку удерживают.
- При `SEND_LONG_PRESS_ON_THRESHOLD=0` Long отправляется один раз после отпускания, повторная отправка отключена.
У каждой кнопки отдельное состояние и очередь событий. Передача ESP-NOW не приостанавливает физический опрос кнопок. Счётчики `successful`/`failed` показывают статус отправки на уровне ESP-NOW, но не являются подтверждением того, что WLED принял пакет и выполнил команду.
Если набор 0 включён, его девять исходных кодов одиночных нажатий остаются неизменными для обратной совместимости:
| Кнопка | Фиксированный код |
|---|---:|
| OFF | 1 |
| ON | 3 |
| 2/Left | 5 |
| 1/Upper | 12 |
| 4/Right | 19 |
| 3/Lower | 26 |
| Brightness+ | 33 |
| Brightness- | 35 |
| Center/Sleep | 37 |
Все остальные режимы кнопок и технические коды наборов распределяются динамически. Распределитель обрабатывает включённые наборы по возрастанию номера; внутри набора кнопки идут в таком порядке: ON, OFF, Center/Sleep, 1/Upper, 2/Left, 3/Lower, 4/Right, Brightness-, Brightness+. Для каждой кнопки выделяются Short и доступные режимы Double/Triple/... до заданного максимума, затем Long, если он включён. Технический код набора выделяется перед режимами кнопок этого набора.
Таблица сборки является главным источником актуального распределения: изменение настроек может изменить динамические коды.
### 2.8 Сборка

Проект использует окружение PlatformIO `esp_wroom_02` для пульта на ESP8266.

1. При необходимости измените `include/WizMoteConfig.h` и `include/BankNConfig.h` до сборки в соответствии с разделом.
2. Выполните сборку в терминале PlatformIO:

   ```bash
   pio run -e esp_wroom_02
   ```

   Либо нажми **Build** в интерфейсе PlatformIO в VS Code.
3. **Обязательно проверьте таблицы распределения кодов в консоли сборки.** Просмотрите каждый включённый набор и все режимы кнопок. Именно таблица показывает соответствие физических кнопок/режимов и передаваемых кодов. Не считайте, что код останется прежним после изменения настроек наборов.
<img width="484" height="895" alt="Code_2026-11-28_12-20-31" src="https://github.com/user-attachments/assets/754c178c-28d3-4365-9057-b402182603d9" />
4. После успешной сборки POST-скрипт создаёт или обновляет в корне проекта `remote.wledN.json` для каждого включённого набора. Файлы отключённых наборов удаляются.

Готовый бинарный файл прошивки находится здесь:

```text
.pio/build/esp_wroom_02/firmware.bin
```
PRE-скрипт до компиляции проверяет настройки наборов и кнопок, распределяет коды и создаёт `include/WizMoteCodeMap.h`. POST-скрипт генерирует WLED-шаблоны только после успешного создания бинарного файла. Если сборка завершилась ошибкой, не считайте существующие `remote.wledN.json` актуальными для неудачной конфигурации.

Тесты инструментов сборки используют только стандартную библиотеку Python. Запускайте их из корневого каталога проекта:

```bash
python -m unittest discover -s tests -v
```

Они проверяют валидацию настроек наборов и кнопок, совместимость старых кодов, уникальность кодов и защиту от переполнения, генерацию C++-таблицы кодов, а также создание JSON-шаблонов WLED и команд по умолчанию. Это тесты инструментов на ПК: они не эмулируют ESP8266, физический опрос кнопок или доставку пакетов ESP-NOW по радио.
### 2.9 Подключение UART к пульту

На проверенном пульте выведены площадки `EN`, `3.3V`, `IO0`, `GND`, `RX` и `TX`. К ним необходимо подключить UART-адаптер следующим образом:
| Площадка пульта | USB-UART адаптер / подключение | Назначение |
|---|---|---|
| `3.3V` | Выход 3,3 В или подходящий стабилизированный источник 3,3 В | Питание пульта. **Нельзя подавать 5 В.** |
| `GND` | GND | Общая земля |
| `RX` | `TX` адаптера | Данные UART в пульт |
| `TX` | `RX` адаптера | Данные UART из пульта |
| `IO0` | GND только при входе в режим последовательного загрузчика | Выбор режима загрузки ESP8266 |
| `EN` | 3,3 В / логический HIGH | Разрешение работы микроконтроллера; для обычной работы должен быть HIGH |
Для последовательного программирования `IO0` должен быть LOW в момент входа ESP8266 в загрузчик.

Не подключайте 5-вольтовый UART-сигнал к ESP8266. Если выход 3,3 В адаптера не обеспечивает стабильное питание, используйте подходящий стабилизированный источник 3,3 В и обязательно объединяйте земли. Не оставляйте батарейки в пульте при одновременном питании от адаптера, если схема не исключает обратную подачу питания.
### 2.10 Резервная копия родной прошивки

Перед прошивкой новой версии обязательно сохраните полный дамп SPI Flash родного пульта. Это позволит восстановить заводскую прошивку и остальные данные, если потребуется вернуть пульт в исходное состояние. Объём Flash у проверенного пульта — 2 МБ.

Это можно сделать, например, через esptool из python:
Переведите ESP8266 в режим последовательного загрузчика: замкните `IO0` на `GND`, кратковременно соедините `EN` с `GND`, затем отпустите `EN`, оставив `IO0` подключённым к `GND`. Вместо `COM6` укажите COM-порт своего адаптера, затем выполните команду:

```bash
python -m esptool --chip esp8266 --port COM6 --baud 115200 --before no-reset --after no-reset read-flash 0 0x200000 wizmote_original_firmware.bin
```
Команда считывает все 2 МБ Flash начиная с адреса `0` и сохраняет дамп в файл `wizmote_original_firmware.bin`. Считывание может завершиться ошибкой из-за нестабильного подключения, просто повторите команду несколько раз, пока не получится. Храните эту копию в надёжном месте отдельно от каталога проекта. Описание команды `read-flash` есть в [официальной документации Espressif](https://docs.espressif.com/projects/esptool/en/latest/esp8266/esptool/basic-commands.html#read-flash-contents-read-flash).
### 2.11 Прошивка пульта

После сборки проекта и создания резервной копии родной Flash прошейте `firmware.bin` любым подходящим для адаптера и пульта способом. Для ручной прошивки через esptool следуйте [официальной документации Espressif для ESP8266](https://docs.espressif.com/projects/esptool/en/latest/esp8266/).
После прошивки пульта отключите контакт `IO0` и кратковременно соедините `EN` с `GND`, чтобы перезапустить пульт в обычном режиме. После этого можно проверить его работу, не отключая UART-адаптер полностью.
### 2.12 Интеграция с WLED

Пульт может передавать тот же ESP-NOW-протокол другим совместимым приёмникам, но автоматически созданные JSON-шаблоны предназначены для функции `remote.json` в WLED.

После успешной сборки в корне проекта находятся `remote.wled0.json`, `remote.wled1.json` и т.д. для включённых наборов. Каждый файл содержит фактические коды и подписи кнопок этого набора, включая необязательный технический код и последнюю запись с маркером смены набора `255`.
Для всех выделенных режимов (Short/Double/Triple/.../Long) одной физической кнопки используется команда этой кнопки. Поэтому сразу после сборки шаблон уже содержит работающие команды; для настройки под себя достаточно изменить значения `cmd`.

Для контроллера WLED, назначенного на набор `N`:
1. Возьмите `remote.wledN.json` из корня проекта.
2. Измените команды (`cmd`) в нём на свои при необходимости.
3. Переименуйте (скопируйте) файл в **`remote.json`** (WLED читает `/remote.json`).
4. Загрузите файл в файловую систему WLED через **`http://<wled-ip>/edit`**.
5. Перед следующей сборкой сохраните резервную копию изменённого `remote.json`: при успешной сборке сгенерированные шаблоны перезаписываются.
Каждый контроллер WLED может использовать шаблон набора, назначенного именно ему. Пульт передаёт коды только текущего выбранного набора, поэтому другие контроллеры с шаблонами других наборов не будут выполнять эти команды.
#### 2.12.1 Примеры пользовательских команд

Загрузить пресет 5:

```json
"123": { "label": "ON - Double", "cmd": {"ps": 5} }
```

Циклически переключать пресеты со 100 по 133:

```json
"124": { "label": "ON - Long", "cmd": "P1=100&P2=133&PL=~" }
```

Установить яркость 128:

```json
"125": { "label": "Center/Sleep - Short", "cmd": {"bri": 128} }
```
JSON API WLED поддерживает объекты состояния с параметрами `on`, `bri`, `ps`, `nl` и другими; см. [официальную документацию JSON API](https://kno.wled.ge/interfaces/json-api/). Парсер команд пульта также принимает HTTP API-команды строкой в параметре `cmd`.
### 2.13 Пробуждение и ограничения
Ядро Arduino-ESP8266 предоставляет слабый хук `initVariant()`, который вызывается после базовой инициализации аппаратуры, но до `setup()` скетча. Прошивка переопределяет этот хук и выполняет там ранний сырой опрос GPIO — до Serial, EEPROM, Wi-Fi и обычной инициализации проекта. Опрос длится не более 50 мс, фиксирует первую ненулевую маску кнопок HC165 и передаёт её обычному сканеру событий.
Для раннего чтения используется задержка стабилизации 50 мкс после импульса LOAD; обычный опрос кнопок сохраняет отдельную задержку 50 мкс. Штатный сканер программно сдвигает время начала захваченного нажатия назад на `DEBOUNCE_DELAY`, поэтому отпускание во время оставшейся инициализации всё ещё может сформировать обычное событие.
Остаётся аппаратное ограничение, которое нельзя устранить одной прошивкой: нажатие, завершившееся **до того, как ранний опрос `initVariant()` дошёл до входов HC165**, невозможно восстановить программно. Для захвата такого импульса нужна аппаратная фиксация нажатия или схема, удерживающая сигнал до готовности контроллера. Изменение переносит первую прикладную выборку на более ранний этап, но не может устранить само время загрузки ESP8266.
Для очень коротких пробуждающих нажатий надёжнее удерживать кнопку, пока пульт не включится. Исходный хук описан в [коде запуска ядра Arduino-ESP8266](https://github.com/esp8266/Arduino/blob/master/cores/esp8266/core_esp8266_main.cpp).

**Эксперименты со временем сна (отключены):** предпринимались попытки добавить настраиваемое время бездействия до сна, включая динамическое изменение комбинациями ON/OFF и принудительный сон. На проверенном пульте эти изменения не обеспечили надёжную работу. Экспериментальный контроллер, настройки, скрипт проверки и связанные диагностические средства оставлены для справки, но отключены и не участвуют в сборке.
### 2.14 Ссылки
- [Документация WLED ESP-NOW](https://kno.wled.ge/interfaces/espnow/)
- [Документация WLED JSON API](https://kno.wled.ge/interfaces/json-api/)
- [Исходник ESP-NOW-приёмника WLED 16.0.0](https://raw.githubusercontent.com/wled/WLED/v16.0.0/wled00/remote.cpp)
- [Установка PlatformIO](https://docs.platformio.org/en/latest/core/installation/)
- [Руководство Espressif esptool для ESP8266](https://docs.espressif.com/projects/esptool/en/latest/esp8266/esptool/flashing-firmware.html)
- [Предыдущая прошивка WizMote, расширяющая возможности пульта](https://github.com/jacepetersen12/wled-wizmote-expanded)
- [Более ранняя прошивка WizMote](https://github.com/zango-me/wled_wizmote)
